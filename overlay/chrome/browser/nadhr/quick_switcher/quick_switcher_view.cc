// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/functional/callback.h"
#include "base/i18n/case_conversion.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "base/task/cancelable_task_tracker.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/browser/bookmarks/bookmark_model_factory.h"
#include "chrome/browser/history/history_service_factory.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "chrome/browser/nadhr/quick_switcher/quick_switcher.h"
#include "chrome/browser/nadhr/screenshot/screenshot.h"
#include "chrome/browser/nadhr/tabs/tab_actions.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/top_container_view.h"
#include "chrome/grit/nadhr_strings.h"
#include "components/bookmarks/browser/bookmark_model.h"
#include "components/bookmarks/browser/titled_url_match.h"
#include "components/bookmarks/browser/titled_url_node.h"
#include "components/favicon/content/content_favicon_driver.h"
#include "components/history/core/browser/history_service.h"
#include "components/history/core/browser/history_types.h"
#include "components/keyed_service/core/service_access_type.h"
#include "components/prefs/pref_service.h"
#include "components/tab_groups/tab_group_id.h"
#include "components/tab_groups/tab_group_visual_data.h"
#include "components/tabs/public/tab_group.h"
#include "components/query_parser/query_parser.h"
#include "components/vector_icons/vector_icons.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/accelerators/accelerator.h"
#include "ui/base/base_window.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/base/window_open_disposition.h"
#include "ui/color/color_id.h"
#include "ui/events/event.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/range/range.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/scroll_view.h"
#include "ui/views/controls/styled_label.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/controls/textfield/textfield_controller.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/layout/box_layout_view.h"
#include "ui/views/style/typography.h"
#include "ui/views/widget/widget.h"
#include "url/gurl.h"

namespace nadhr {

namespace {

constexpr int kWidth = 560;
constexpr int kMaxListHeight = 420;
constexpr int kIconSize = 16;
constexpr size_t kMaxPerGroup = 6;
constexpr size_t kMaxCommandsWhenEmpty = 8;

// One result: what is shown and what activating it does.
struct Entry {
  int group;  // IDS_NADHR_QS_GROUP_*
  std::u16string title;
  std::u16string subtitle;  // address (shown left-to-right) or hint
  std::u16string hint;      // keyboard shortcut
  ui::ImageModel icon;
  base::OnceClosure action;
};

// Whether `text` contains `query` (lowercase); `range` gets the first match.
bool Matches(const std::u16string& query, const std::u16string& text, gfx::Range* range) {
  if (query.empty()) {
    *range = gfx::Range();
    return true;
  }
  const std::u16string lower = base::i18n::ToLower(text);
  const size_t at = lower.find(query);
  if (at == std::u16string::npos) {
    return false;
  }
  *range = gfx::Range(at, at + query.size());
  return true;
}

// Activates the tab showing `contents`, in whichever window holds it now.
void ActivateTab(base::WeakPtr<content::WebContents> contents) {
  if (!contents) {
    return;
  }
  for (BrowserWindowInterface* browser : GetAllBrowserWindowInterfaces()) {
    TabStripModel* model = browser->GetTabStripModel();
    const int index = model ? model->GetIndexOfWebContents(contents.get())
                            : TabStripModel::kNoTab;
    if (index != TabStripModel::kNoTab) {
      model->ActivateTabAt(index);
      browser->GetWindow()->Activate();
      return;
    }
  }
}

class ResultRow : public views::Button {
  METADATA_HEADER(ResultRow, views::Button)

 public:
  ResultRow(PressedCallback callback, const Entry& entry, const gfx::Range& match)
      : views::Button(std::move(callback)) {
    auto* layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
        views::BoxLayout::Orientation::kHorizontal, gfx::Insets::VH(6, 10), 10));
    layout->set_cross_axis_alignment(views::BoxLayout::CrossAxisAlignment::kCenter);

    AddChildView(std::make_unique<views::ImageView>(entry.icon));

    auto* text = AddChildView(std::make_unique<views::BoxLayoutView>());
    text->SetOrientation(views::BoxLayout::Orientation::kVertical);
    layout->SetFlexForView(text, 1);
    auto* title = text->AddChildView(std::make_unique<views::StyledLabel>());
    title->SetText(entry.title);
    if (!match.is_empty()) {
      views::StyledLabel::RangeStyleInfo emphasis;
      emphasis.text_style = views::style::STYLE_EMPHASIZED;
      title->AddStyleRange(match, emphasis);
    }
    title->SetHorizontalAlignment(gfx::ALIGN_TO_HEAD);
    if (!entry.subtitle.empty()) {
      auto* subtitle = text->AddChildView(std::make_unique<views::Label>(
          entry.subtitle, views::style::CONTEXT_LABEL, views::style::STYLE_SECONDARY));
      subtitle->SetHorizontalAlignment(gfx::ALIGN_TO_HEAD);
      subtitle->SetElideBehavior(gfx::ELIDE_TAIL);
    }
    if (!entry.hint.empty()) {
      AddChildView(std::make_unique<views::Label>(
          entry.hint, views::style::CONTEXT_LABEL, views::style::STYLE_SECONDARY));
    }
    GetViewAccessibility().SetName(entry.subtitle.empty()
                                       ? entry.title
                                       : entry.title + u", " + entry.subtitle);
  }

  void SetSelected(bool selected) {
    SetBackground(selected ? views::CreateRoundedRectBackground(
                                 ui::kColorMenuItemBackgroundHighlighted, 8)
                           : nullptr);
    if (selected) {
      ScrollViewToVisible();
    }
  }
};

BEGIN_METADATA(ResultRow)
END_METADATA

// Contents of the bubble. (BubbleDialogDelegateView cannot be subclassed
// outside its friend list, so the bubble is a BubbleDialogDelegate that hosts
// this view; see QuickSwitcher below.)
class QuickSwitcherView : public views::View, public views::TextfieldController {
  METADATA_HEADER(QuickSwitcherView, views::View)

 public:
  QuickSwitcherView(BrowserWindowInterface* browser, BrowserView* browser_view)
      : browser_(browser), browser_view_(browser_view) {
    SetLayoutManager(std::make_unique<views::BoxLayout>(
        views::BoxLayout::Orientation::kVertical, gfx::Insets(), 8));

    textfield_ = AddChildView(std::make_unique<views::Textfield>());
    textfield_->SetPlaceholderText(l10n_util::GetStringUTF16(IDS_NADHR_QS_PLACEHOLDER));
    textfield_->GetViewAccessibility().SetName(
        l10n_util::GetStringUTF16(IDS_NADHR_QS_TITLE));
    textfield_->set_controller(this);

    auto* scroll = AddChildView(std::make_unique<views::ScrollView>());
    scroll->ClipHeightTo(0, kMaxListHeight);
    scroll->SetDrawOverflowIndicator(false);
    list_ = scroll->SetContents(std::make_unique<views::BoxLayoutView>());
    list_->SetOrientation(views::BoxLayout::Orientation::kVertical);

    Rebuild();
  }

  views::Textfield* textfield() { return textfield_; }

  // views::TextfieldController:
  void ContentsChanged(views::Textfield* sender,
                       const std::u16string& new_contents) override {
    query_ = base::i18n::ToLower(new_contents);
    history_.clear();
    tracker_.TryCancelAll();
    Rebuild();
    QueryHistory();
  }

  bool HandleKeyEvent(views::Textfield* sender, const ui::KeyEvent& event) override {
    if (event.type() != ui::EventType::kKeyPressed || rows_.empty()) {
      return false;
    }
    switch (event.key_code()) {
      case ui::VKEY_DOWN:
        Select((selected_ + 1) % rows_.size());
        return true;
      case ui::VKEY_UP:
        Select((selected_ + rows_.size() - 1) % rows_.size());
        return true;
      case ui::VKEY_RETURN:
        Activate(selected_);
        return true;
      default:
        return false;
    }
  }

 private:
  Profile* profile() { return browser_->GetProfile(); }

  std::u16string Accelerator(int command_id) {
    ui::Accelerator accelerator;
    return browser_view_->GetAccelerator(command_id, &accelerator)
               ? accelerator.GetShortcutText()
               : std::u16string();
  }

  void AddCommand(std::vector<Entry>& out, int string_id, const gfx::VectorIcon& icon,
                  base::OnceClosure action, int command_id = 0,
                  std::u16string title = std::u16string()) {
    out.push_back({IDS_NADHR_QS_GROUP_COMMANDS,
                   title.empty() ? l10n_util::GetStringUTF16(string_id) : title,
                   std::u16string(), command_id ? Accelerator(command_id) : std::u16string(),
                   ui::ImageModel::FromVectorIcon(icon, ui::kColorIcon, kIconSize),
                   std::move(action)});
  }

  void AddBrowserCommand(std::vector<Entry>& out, int string_id, int command_id,
                         const gfx::VectorIcon& icon) {
    AddCommand(out, string_id, icon,
               base::BindOnce(
                   [](base::WeakPtr<BrowserWindowInterface> browser, int command) {
                     if (browser) {
                       chrome::ExecuteCommand(browser.get(), command);
                     }
                   },
                   browser_->GetWeakPtr(), command_id),
               command_id);
  }

  void AddUrlCommand(std::vector<Entry>& out, int string_id, const char* url,
                     const gfx::VectorIcon& icon) {
    AddCommand(out, string_id, icon,
               base::BindOnce(
                   [](base::WeakPtr<BrowserWindowInterface> browser, GURL url) {
                     if (browser) {
                       browser->OpenGURL(url, WindowOpenDisposition::kNewForegroundTab);
                     }
                   },
                   browser_->GetWeakPtr(), GURL(url)));
  }

  std::vector<Entry> Commands() {
    std::vector<Entry> out;
    AddBrowserCommand(out, IDS_NADHR_QS_CMD_NEW_TAB, IDC_NEW_TAB, vector_icons::kAdd2Icon);
    AddBrowserCommand(out, IDS_NADHR_QS_CMD_NEW_WINDOW, IDC_NEW_WINDOW,
                      vector_icons::kAdd2Icon);
    AddBrowserCommand(out, IDS_NADHR_QS_CMD_REOPEN_TAB, IDC_RESTORE_TAB,
                      vector_icons::kHistoryIcon);
    AddBrowserCommand(out, IDS_NADHR_QS_CMD_CLOSE_TAB, IDC_CLOSE_TAB,
                      vector_icons::kCloseIcon);
    AddBrowserCommand(out, IDS_NADHR_QS_CMD_SETTINGS, IDC_OPTIONS,
                      vector_icons::kSettingsIcon);
    AddUrlCommand(out, IDS_NADHR_QS_CMD_CUSTOMIZE,
                  "chrome://settings/appearance?nadhrCustomize",
                  vector_icons::kSettingsIcon);
    AddBrowserCommand(out, IDS_NADHR_QS_CMD_DOWNLOADS, IDC_SHOW_DOWNLOADS,
                      vector_icons::kDownloadIcon);
    AddBrowserCommand(out, IDS_NADHR_QS_CMD_HISTORY, IDC_SHOW_HISTORY,
                      vector_icons::kHistoryIcon);
    AddUrlCommand(out, IDS_NADHR_QS_CMD_PERFORMANCE, "chrome://nadhr-performance/",
                  vector_icons::kSettingsIcon);
    AddBrowserCommand(out, IDS_NADHR_QS_CMD_TASK_MANAGER, IDC_TASK_MANAGER,
                      vector_icons::kSettingsIcon);
    AddBrowserCommand(out, IDS_NADHR_QS_CMD_SPLIT, IDC_NEW_SPLIT_TAB,
                      vector_icons::kAdd2Icon);
    AddBrowserCommand(out, IDS_NADHR_QS_CMD_VERTICAL_TABS, IDC_TOGGLE_VERTICAL_TABS,
                      vector_icons::kSettingsIcon);
    AddCommand(out, IDS_NADHR_QS_CMD_SCREENSHOT, vector_icons::kSearchIcon,
               base::BindOnce(
                   [](base::WeakPtr<BrowserWindowInterface> browser) {
                     content::WebContents* contents =
                         browser ? browser->GetTabStripModel()->GetActiveWebContents()
                                 : nullptr;
                     if (contents) {
                       screenshot::Start(contents, screenshot::Mode::kRegion);
                     }
                   },
                   browser_->GetWeakPtr()));
    AddCommand(out, IDS_NADHR_QS_CMD_SUSPEND, vector_icons::kSettingsIcon,
               base::BindOnce(
                   [](base::WeakPtr<BrowserWindowInterface> browser) {
                     if (!browser) {
                       return;
                     }
                     TabStripModel* model = browser->GetTabStripModel();
                     std::vector<content::WebContents*> background;
                     for (int i = 0; i < model->count(); ++i) {
                       if (i != model->active_index()) {
                         background.push_back(model->GetWebContentsAt(i));
                       }
                     }
                     SuspendTabs(background);  // Protected tabs are kept.
                   },
                   browser_->GetWeakPtr()));
    // Layouts (unless set by policy).
    if (!profile()->GetPrefs()->IsManagedPreference(prefs::kLayout)) {
      static constexpr std::pair<nadhr::Layout, int> kLayouts[] = {
          {nadhr::Layout::kClassic, IDS_NADHR_LAYOUT_CLASSIC},
          {nadhr::Layout::kDynamic, IDS_NADHR_LAYOUT_DYNAMIC},
          {nadhr::Layout::kCompact, IDS_NADHR_LAYOUT_COMPACT},
          {nadhr::Layout::kVertical, IDS_NADHR_LAYOUT_VERTICAL},
          {nadhr::Layout::kFocus, IDS_NADHR_LAYOUT_FOCUS},
      };
      for (const auto& [layout, name] : kLayouts) {
        AddCommand(out, 0, vector_icons::kSettingsIcon,
                   base::BindOnce(
                       [](base::WeakPtr<BrowserWindowInterface> browser, nadhr::Layout layout) {
                         if (browser) {
                           browser->GetProfile()->GetPrefs()->SetInteger(
                               prefs::kLayout, static_cast<int>(layout));
                         }
                       },
                       browser_->GetWeakPtr(), layout),
                   0,
                   l10n_util::GetStringFUTF16(IDS_NADHR_QS_CMD_LAYOUT,
                                              l10n_util::GetStringUTF16(name)));
      }
    }
    return out;
  }

  // Open tabs and tab groups of this profile, in every window.
  void AddTabs(std::vector<Entry>& tabs, std::vector<Entry>& groups) {
    for (BrowserWindowInterface* browser : GetAllBrowserWindowInterfaces()) {
      if (browser->GetProfile() != profile()) {
        continue;  // Other profiles and private windows stay separate.
      }
      TabStripModel* model = browser->GetTabStripModel();
      if (!model) {
        continue;
      }
      for (int i = 0; i < model->count(); ++i) {
        content::WebContents* contents = model->GetWebContentsAt(i);
        auto* favicon = favicon::ContentFaviconDriver::FromWebContents(contents);
        tabs.push_back({IDS_NADHR_QS_GROUP_TABS, contents->GetTitle(),
                        base::UTF8ToUTF16(contents->GetLastCommittedURL().spec()),
                        std::u16string(),
                        favicon && favicon->FaviconIsValid()
                            ? ui::ImageModel::FromImage(favicon->GetFavicon())
                            : ui::ImageModel::FromVectorIcon(vector_icons::kSearchIcon,
                                                             ui::kColorIcon, kIconSize),
                        base::BindOnce(&ActivateTab, contents->GetWeakPtr())});
      }
      if (TabGroupModel* group_model = model->group_model()) {
        for (const tab_groups::TabGroupId& id : group_model->ListTabGroups()) {
          const gfx::Range range = group_model->GetTabGroup(id)->ListTabs();
          if (range.is_empty()) {
            continue;
          }
          std::u16string title = group_model->GetTabGroup(id)->visual_data()->title();
          groups.push_back({IDS_NADHR_QS_GROUP_TAB_GROUPS, title,
                            std::u16string(), std::u16string(),
                            ui::ImageModel::FromVectorIcon(vector_icons::kFolderOpenIcon,
                                                           ui::kColorIcon, kIconSize),
                            base::BindOnce(&ActivateTab,
                                           model->GetWebContentsAt(static_cast<int>(
                                               range.start()))->GetWeakPtr())});
        }
      }
    }
  }

  void AddBookmarks(std::vector<Entry>& out) {
    bookmarks::BookmarkModel* model = BookmarkModelFactory::GetForBrowserContext(profile());
    if (!model || !model->loaded() || query_.empty()) {
      return;
    }
    for (const bookmarks::TitledUrlMatch& match : model->GetBookmarksMatching(
             query_, kMaxPerGroup, query_parser::MatchingAlgorithm::DEFAULT)) {
      const GURL url = match.node->GetTitledUrlNodeUrl();
      out.push_back({IDS_NADHR_QS_GROUP_BOOKMARKS,
                     std::u16string(match.node->GetTitledUrlNodeTitle()),
                     base::UTF8ToUTF16(url.spec()), std::u16string(),
                     ui::ImageModel::FromVectorIcon(vector_icons::kStarFilledIcon,
                                                    ui::kColorIcon, kIconSize),
                     OpenUrlAction(url)});
    }
  }

  base::OnceClosure OpenUrlAction(const GURL& url) {
    return base::BindOnce(
        [](base::WeakPtr<BrowserWindowInterface> browser, GURL url) {
          if (browser) {
            browser->OpenGURL(url, WindowOpenDisposition::kNewForegroundTab);
          }
        },
        browser_->GetWeakPtr(), url);
  }

  // History is searched only for a typed query, at most kMaxPerGroup results,
  // in the history database of this profile (none in private windows).
  void QueryHistory() {
    if (query_.empty()) {
      return;
    }
    history::HistoryService* history = HistoryServiceFactory::GetForProfile(
        profile(), ServiceAccessType::EXPLICIT_ACCESS);
    if (!history) {
      return;
    }
    history::QueryOptions options;
    options.max_count = kMaxPerGroup;
    history->QueryHistory(query_, options,
                          base::BindOnce(&QuickSwitcherView::OnHistory,
                                         weak_factory_.GetWeakPtr(), query_),
                          &tracker_);
  }

  void OnHistory(std::u16string query, history::QueryResults results) {
    if (query != query_) {
      return;
    }
    history_.clear();
    for (const history::URLResult& result : results) {
      history_.push_back({result.title(), result.url()});
    }
    Rebuild();
  }

  void Rebuild() {
    std::vector<Entry> commands = Commands();
    std::vector<Entry> tabs;
    std::vector<Entry> groups;
    AddTabs(tabs, groups);
    std::vector<Entry> bookmarks;
    AddBookmarks(bookmarks);
    std::vector<Entry> history;
    for (const auto& [title, url] : history_) {
      history.push_back({IDS_NADHR_QS_GROUP_HISTORY, title.empty() ? base::UTF8ToUTF16(url.spec()) : title,
                         base::UTF8ToUTF16(url.spec()), std::u16string(),
                         ui::ImageModel::FromVectorIcon(vector_icons::kHistoryIcon,
                                                        ui::kColorIcon, kIconSize),
                         OpenUrlAction(url)});
    }

    list_->RemoveAllChildViews();
    rows_.clear();
    entries_.clear();
    const size_t command_limit = query_.empty() ? kMaxCommandsWhenEmpty : kMaxPerGroup;
    // Tabs first when searching: switching tabs is the most common use.
    std::vector<std::pair<std::vector<Entry>*, size_t>> order = {
        {&tabs, kMaxPerGroup}, {&commands, command_limit}, {&groups, kMaxPerGroup},
        {&bookmarks, kMaxPerGroup}, {&history, kMaxPerGroup}};
    if (query_.empty()) {
      std::swap(order[0], order[1]);
    }
    for (auto& [group, limit] : order) {
      size_t shown = 0;
      for (Entry& entry : *group) {
        gfx::Range match;
        if (shown == limit || (!Matches(query_, entry.title, &match) &&
                               !Matches(query_, entry.subtitle, &match))) {
          continue;
        }
        if (!Matches(query_, entry.title, &match)) {
          match = gfx::Range();
        }
        if (shown++ == 0) {
          auto* heading = list_->AddChildView(std::make_unique<views::Label>(
              l10n_util::GetStringUTF16(entry.group), views::style::CONTEXT_LABEL,
              views::style::STYLE_SECONDARY));
          heading->SetHorizontalAlignment(gfx::ALIGN_TO_HEAD);
          heading->SetBorder(views::CreateEmptyBorder(gfx::Insets::TLBR(8, 10, 2, 10)));
        }
        const size_t index = entries_.size();
        rows_.push_back(list_->AddChildView(std::make_unique<ResultRow>(
            base::BindRepeating(&QuickSwitcherView::Activate, base::Unretained(this),
                                index),
            entry, match)));
        entries_.push_back(std::move(entry));
      }
    }
    if (rows_.empty()) {
      list_->AddChildView(std::make_unique<views::Label>(
          l10n_util::GetStringUTF16(IDS_NADHR_QS_NO_RESULTS), views::style::CONTEXT_LABEL,
          views::style::STYLE_SECONDARY));
    }
    selected_ = 0;
    if (!rows_.empty()) {
      rows_[0]->SetSelected(true);
    }
    if (GetWidget() && GetWidget()->widget_delegate()->AsBubbleDialogDelegate()) {
      GetWidget()->widget_delegate()->AsBubbleDialogDelegate()->SizeToContents();
    }
  }

  void Select(size_t index) {
    rows_[selected_]->SetSelected(false);
    selected_ = index;
    rows_[selected_]->SetSelected(true);
    textfield_->GetViewAccessibility().AnnounceText(
        rows_[selected_]->GetViewAccessibility().GetCachedName());
  }

  void Activate(size_t index) {
    if (index >= entries_.size()) {
      return;
    }
    base::OnceClosure action = std::move(entries_[index].action);
    // Close before acting (the action may open or close windows). The
    // bubble is destroyed later (QuickSwitcher::OnClosed), not during this
    // key or click handler.
    GetWidget()->Close();
    if (action) {
      std::move(action).Run();
    }
  }

  const raw_ptr<BrowserWindowInterface> browser_;
  const raw_ptr<BrowserView> browser_view_;
  raw_ptr<views::Textfield> textfield_ = nullptr;
  raw_ptr<views::BoxLayoutView> list_ = nullptr;
  std::u16string query_;
  std::vector<std::pair<std::u16string, GURL>> history_;
  std::vector<Entry> entries_;
  std::vector<raw_ptr<ResultRow>> rows_;
  size_t selected_ = 0;
  base::CancelableTaskTracker tracker_;
  base::WeakPtrFactory<QuickSwitcherView> weak_factory_{this};
};

BEGIN_METADATA(QuickSwitcherView)
END_METADATA

// Owns the bubble (delegate and client-owned widget) and deletes itself once
// the bubble has closed.
class QuickSwitcher {
 public:
  QuickSwitcher(BrowserWindowInterface* browser, BrowserView* browser_view)
      : delegate_(std::make_unique<views::BubbleDialogDelegate>(
            browser_view->top_container(), views::BubbleBorder::TOP_CENTER)) {
    delegate_->SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
    delegate_->SetShowCloseButton(false);
    delegate_->set_fixed_width(kWidth);
    delegate_->set_margins(gfx::Insets(8));
    delegate_->SetAccessibleTitle(l10n_util::GetStringUTF16(IDS_NADHR_QS_TITLE));
    QuickSwitcherView* view = delegate_->SetContentsView(
        std::make_unique<QuickSwitcherView>(browser, browser_view));
    delegate_->SetInitiallyFocusedView(view->textfield());
    widget_ = views::BubbleDialogDelegate::CreateBubble(
        delegate_.get(),
        base::BindOnce(&QuickSwitcher::OnClosed, base::Unretained(this)));
    widget_->Show();
  }
  QuickSwitcher(const QuickSwitcher&) = delete;
  QuickSwitcher& operator=(const QuickSwitcher&) = delete;
  ~QuickSwitcher() = default;

 private:
  void OnClosed(views::Widget::ClosedReason) {
    widget_->Hide();
    base::SequencedTaskRunner::GetCurrentDefault()->DeleteSoon(FROM_HERE, this);
  }

  // Declared first: the widget is destroyed before its delegate.
  std::unique_ptr<views::BubbleDialogDelegate> delegate_;
  std::unique_ptr<views::Widget> widget_;
};

}  // namespace

void ShowQuickSwitcher(BrowserWindowInterface* browser) {
  BrowserView* browser_view = BrowserView::GetBrowserViewForBrowser(browser);
  if (!browser_view || !browser_view->top_container()) {
    return;
  }
  new QuickSwitcher(browser, browser_view);  // Deletes itself on close.
}

}  // namespace nadhr
