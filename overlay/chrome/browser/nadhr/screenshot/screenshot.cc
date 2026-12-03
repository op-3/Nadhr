// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/screenshot/screenshot.h"

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/base64.h"
#include "base/containers/span.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/memory/weak_ptr.h"
#include "base/strings/string_view_util.h"
#include "base/strings/stringprintf.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "base/task/thread_pool.h"
#include "base/time/time.h"
#include "base/values.h"
#include "chrome/browser/download/download_prefs.h"
#include "chrome/browser/image_editor/screenshot_flow.h"
#include "chrome/browser/platform_util.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/grit/nadhr_strings.h"
#include "components/constrained_window/constrained_window_views.h"
#include "components/input/native_web_keyboard_event.h"
#include "content/public/browser/devtools_agent_host.h"
#include "content/public/browser/devtools_agent_host_client.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/render_widget_host.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_observer.h"
#include "content/public/browser/web_contents_user_data.h"
#include "third_party/blink/public/common/input/web_input_event.h"
#include "third_party/blink/public/common/input/web_keyboard_event.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/base/clipboard/clipboard_buffer.h"
#include "ui/base/clipboard/scoped_clipboard_writer.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/base/mojom/ui_base_types.mojom.h"
#include "ui/base/models/image_model.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/codec/png_codec.h"
#include "ui/gfx/geometry/size.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/button/md_text_button.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/layout/fill_layout.h"
#include "ui/views/widget/widget.h"
#include "ui/views/window/dialog_delegate.h"

namespace nadhr::screenshot {

namespace {

// GPU textures limit very tall captures; longer pages are cut at this height.
constexpr double kMaxFullPageHeightCss = 16384;
constexpr int kPreviewMaxWidth = 480;
constexpr int kPreviewMaxHeight = 320;

// Saves a PNG into the download directory, then shows it in its folder.
void SavePng(Profile* profile, SkBitmap bitmap) {
  const base::FilePath dir = DownloadPrefs::FromBrowserContext(profile)->DownloadPath();
  base::Time::Exploded t;
  base::Time::Now().LocalExplode(&t);
  const std::string name =
      base::StringPrintf("Nadhr screenshot %04d-%02d-%02d %02d.%02d.%02d.png", t.year, t.month,
                         t.day_of_month, t.hour, t.minute, t.second);
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(
          [](base::FilePath dir, std::string name, SkBitmap bitmap) -> base::FilePath {
            std::optional<std::vector<uint8_t>> png =
                gfx::PNGCodec::EncodeBGRASkBitmap(bitmap, /*discard_transparency=*/false);
            if (!png) {
              return base::FilePath();
            }
            const base::FilePath path = base::GetUniquePath(dir.AppendASCII(name));
            if (path.empty() || !base::WriteFile(path, *png)) {
              return base::FilePath();
            }
            return path;
          },
          dir, name, std::move(bitmap)),
      base::BindOnce(
          [](base::WeakPtr<Profile> profile, base::FilePath path) {
            if (profile && !path.empty()) {
              platform_util::ShowItemInFolder(profile.get(), path);
            }
          },
          profile->GetWeakPtr()));
}

void CopyToClipboard(const SkBitmap& bitmap) {
  ui::ScopedClipboardWriter(ui::ClipboardBuffer::kCopyPaste).WriteImage(bitmap);
}

// The preview: the captured image with Download PNG (default), Copy and
// Cancel. Escape cancels. DialogDelegateView cannot be subclassed outside its
// friend list, so this owns a DialogDelegate and its client-owned widget, and
// deletes itself after the dialog closes.
class PreviewDialog {
 public:
  static void Show(Profile* profile, SkBitmap bitmap, content::WebContents* contents) {
    new PreviewDialog(profile, std::move(bitmap), contents);
  }
  PreviewDialog(const PreviewDialog&) = delete;
  PreviewDialog& operator=(const PreviewDialog&) = delete;
  ~PreviewDialog() = default;

 private:
  PreviewDialog(Profile* profile, SkBitmap bitmap, content::WebContents* contents)
      : profile_(profile->GetWeakPtr()), bitmap_(std::move(bitmap)) {
    delegate_.SetTitle(l10n_util::GetStringUTF16(IDS_NADHR_SCREENSHOT_PREVIEW_TITLE));
    delegate_.SetModalType(ui::mojom::ModalType::kChild);
    delegate_.SetShowCloseButton(true);
    delegate_.SetOwnershipOfNewWidget(views::Widget::InitParams::CLIENT_OWNS_WIDGET);
    delegate_.SetButtonLabel(ui::mojom::DialogButton::kOk,
                             l10n_util::GetStringUTF16(IDS_NADHR_SCREENSHOT_DOWNLOAD));
    delegate_.SetAcceptCallback(
        base::BindOnce(&PreviewDialog::Download, base::Unretained(this)));
    delegate_.SetExtraView(std::make_unique<views::MdTextButton>(
        base::BindRepeating(&PreviewDialog::Copy, base::Unretained(this)),
        l10n_util::GetStringUTF16(IDS_NADHR_SCREENSHOT_COPY)));

    auto image = std::make_unique<views::ImageView>();
    image->SetImage(ui::ImageModel::FromImageSkia(
        gfx::ImageSkia::CreateFrom1xBitmap(bitmap_)));
    const double scale =
        std::min({1.0, kPreviewMaxWidth / std::max(1.0, double(bitmap_.width())),
                  kPreviewMaxHeight / std::max(1.0, double(bitmap_.height()))});
    image->SetImageSize(gfx::Size(std::max(1, int(bitmap_.width() * scale)),
                                  std::max(1, int(bitmap_.height() * scale))));
    image->GetViewAccessibility().SetName(
        l10n_util::GetStringUTF16(IDS_NADHR_SCREENSHOT_PREVIEW_TITLE));
    delegate_.SetContentsView(std::move(image));

    widget_ = constrained_window::ShowWebModalDialogViewsOwned(
        &delegate_, contents, views::Widget::InitParams::CLIENT_OWNS_WIDGET);
    widget_->MakeCloseSynchronous(
        base::BindOnce(&PreviewDialog::OnClosed, base::Unretained(this)));
  }

  void Download() {
    if (profile_) {
      SavePng(profile_.get(), bitmap_);
    }
  }

  void Copy() {
    CopyToClipboard(bitmap_);
    widget_->Close();
  }

  // Destroyed later, not inside the button or key handler that closed it.
  void OnClosed(views::Widget::ClosedReason) {
    widget_->Hide();
    base::SequencedTaskRunner::GetCurrentDefault()->DeleteSoon(FROM_HERE, this);
  }

  base::WeakPtr<Profile> profile_;
  const SkBitmap bitmap_;
  // Declared before the widget: the widget is destroyed first.
  views::DialogDelegate delegate_;
  std::unique_ptr<views::Widget> widget_;
};

// One screenshot in progress for a tab.
class Session : public content::WebContentsUserData<Session>,
                public content::WebContentsObserver,
                public content::DevToolsAgentHostClient {
 public:
  ~Session() override { Detach(); }

  void Begin(Mode mode) {
    if (mode != Mode::kRegion && !Attach()) {
      Finish(std::nullopt);  // Deletes this.
      return;
    }
    switch (mode) {
      case Mode::kRegion:
        flow_ = std::make_unique<image_editor::ScreenshotFlow>(web_contents());
        flow_->Start(base::BindOnce(&Session::OnRegionCaptured, weak_factory_.GetWeakPtr()));
        return;
      case Mode::kVisible:
        Send("Page.captureScreenshot", base::DictValue().Set("format", "png"),
             base::BindOnce(&Session::OnScreenshot, weak_factory_.GetWeakPtr()));
        return;
      case Mode::kFullPage:
        Send("Page.getLayoutMetrics", base::DictValue(),
             base::BindOnce(&Session::OnLayoutForFullPage, weak_factory_.GetWeakPtr()));
        return;
      case Mode::kElement:
        WatchEscape();
        Send("DOM.enable", base::DictValue(), {});
        Send("Overlay.enable", base::DictValue(), {});
        Send("Overlay.setInspectMode",
             base::DictValue()
                 .Set("mode", "searchForNode")
                 .Set("highlightConfig",
                      base::DictValue()
                          .Set("showInfo", true)
                          .Set("contentColor", base::DictValue()
                                                   .Set("r", 11).Set("g", 111)
                                                   .Set("b", 106).Set("a", 0.35))
                          .Set("borderColor", base::DictValue()
                                                  .Set("r", 11).Set("g", 111)
                                                  .Set("b", 106).Set("a", 1.0))),
             {});
        return;
    }
  }

 private:
  friend class content::WebContentsUserData<Session>;
  using ResultCallback = base::OnceCallback<void(base::DictValue)>;

  explicit Session(content::WebContents* contents)
      : content::WebContentsUserData<Session>(*contents),
        content::WebContentsObserver(contents) {}

  // Ends the session; may delete `this`.
  void Finish(std::optional<SkBitmap> bitmap) {
    content::WebContents* contents = web_contents();
    Detach();
    if (bitmap && !bitmap->drawsNothing() && contents) {
      Profile* profile = Profile::FromBrowserContext(contents->GetBrowserContext());
      PreviewDialog::Show(profile, std::move(*bitmap), contents);
    }
    if (contents) {
      contents->RemoveUserData(UserDataKey());  // Deletes this.
    }
  }

  void OnRegionCaptured(const image_editor::ScreenshotCaptureResult& result) {
    if (result.result_code != image_editor::ScreenshotCaptureResultCode::SUCCESS ||
        result.image.IsEmpty()) {
      Finish(std::nullopt);  // Escape, navigation or failure.
      return;
    }
    Finish(result.image.AsBitmap());
  }

  // DevTools.

  bool Attach() {
    agent_host_ = content::DevToolsAgentHost::GetOrCreateFor(web_contents());
    if (agent_host_ && !agent_host_->AttachClient(this)) {
      agent_host_ = nullptr;
    }
    return agent_host_ != nullptr;
  }

  void Detach() {
    StopWatchingEscape();
    if (agent_host_) {
      agent_host_->DetachClient(this);
      agent_host_ = nullptr;
    }
    flow_.reset();
  }

  void Send(const std::string& method, base::DictValue params, ResultCallback callback) {
    if (!agent_host_) {
      return;  // Detached; the session is already finishing.
    }
    const int id = ++last_id_;
    if (callback) {
      pending_[id] = std::move(callback);
    }
    std::string json;
    base::JSONWriter::Write(
        base::DictValue().Set("id", id).Set("method", method).Set("params", std::move(params)),
        &json);
    agent_host_->DispatchProtocolMessage(this, base::as_byte_span(json));
  }

  // content::DevToolsAgentHostClient:
  void DispatchProtocolMessage(content::DevToolsAgentHost* host,
                               base::span<const uint8_t> message) override {
    std::optional<base::DictValue> dict =
        base::JSONReader::ReadDict(base::as_string_view(message), 0);
    if (!dict) {
      return;
    }
    if (std::optional<int> id = dict->FindInt("id")) {
      auto it = pending_.find(*id);
      if (it == pending_.end()) {
        return;
      }
      ResultCallback callback = std::move(it->second);
      pending_.erase(it);
      base::DictValue* result = dict->FindDict("result");
      if (!result) {
        Finish(std::nullopt);  // Command failed (e.g. page not capturable).
        return;
      }
      std::move(callback).Run(std::move(*result));
      return;
    }
    const std::string* method = dict->FindString("method");
    const base::DictValue* params = dict->FindDict("params");
    if (method && params && *method == "Overlay.inspectNodeRequested") {
      if (std::optional<int> node = params->FindInt("backendNodeId")) {
        OnElementChosen(*node);
      }
    }
  }

  void AgentHostClosed(content::DevToolsAgentHost* host) override {
    agent_host_ = nullptr;
    Finish(std::nullopt);
  }

  // Full page: size the capture to the document, then capture beyond the
  // viewport.
  void OnLayoutForFullPage(base::DictValue metrics) {
    const base::DictValue* size = metrics.FindDict("cssContentSize");
    const double width = size ? size->FindDouble("width").value_or(0) : 0;
    const double height = size ? size->FindDouble("height").value_or(0) : 0;
    if (width <= 0 || height <= 0) {
      Finish(std::nullopt);
      return;
    }
    CaptureClip(0, 0, width, std::min(height, kMaxFullPageHeightCss));
  }

  void CaptureClip(double x, double y, double width, double height) {
    Send("Page.captureScreenshot",
         base::DictValue()
             .Set("format", "png")
             .Set("captureBeyondViewport", true)
             .Set("clip", base::DictValue()
                              .Set("x", x).Set("y", y)
                              .Set("width", width).Set("height", height)
                              .Set("scale", 1.0)),
         base::BindOnce(&Session::OnScreenshot, weak_factory_.GetWeakPtr()));
  }

  // Element: the box model is in viewport coordinates; the clip is in
  // document coordinates, so add the scroll offset.
  void OnElementChosen(int backend_node_id) {
    StopWatchingEscape();
    Send("Overlay.setInspectMode", base::DictValue().Set("mode", "none"), {});
    Send("DOM.getBoxModel", base::DictValue().Set("backendNodeId", backend_node_id),
         base::BindOnce(&Session::OnBoxModel, weak_factory_.GetWeakPtr()));
  }

  void OnBoxModel(base::DictValue result) {
    const base::DictValue* model = result.FindDict("model");
    const base::ListValue* quad = model ? model->FindList("border") : nullptr;
    if (!quad || quad->size() != 8) {
      Finish(std::nullopt);
      return;
    }
    double min_x = 1e9, min_y = 1e9, max_x = -1e9, max_y = -1e9;
    for (size_t i = 0; i < 8; i += 2) {
      const double qx = (*quad)[i].GetIfDouble().value_or(0);
      const double qy = (*quad)[i + 1].GetIfDouble().value_or(0);
      min_x = std::min(min_x, qx);
      max_x = std::max(max_x, qx);
      min_y = std::min(min_y, qy);
      max_y = std::max(max_y, qy);
    }
    box_ = {min_x, min_y, max_x - min_x, max_y - min_y};  // x, y, width, height
    Send("Page.getLayoutMetrics", base::DictValue(),
         base::BindOnce(&Session::OnLayoutForElement, weak_factory_.GetWeakPtr()));
  }

  void OnLayoutForElement(base::DictValue metrics) {
    const base::DictValue* viewport = metrics.FindDict("cssLayoutViewport");
    const double page_x = viewport ? viewport->FindDouble("pageX").value_or(0) : 0;
    const double page_y = viewport ? viewport->FindDouble("pageY").value_or(0) : 0;
    if (box_[2] < 1 || box_[3] < 1) {
      Finish(std::nullopt);
      return;
    }
    CaptureClip(box_[0] + page_x, box_[1] + page_y, box_[2],
                std::min(box_[3], kMaxFullPageHeightCss));
  }

  void OnScreenshot(base::DictValue result) {
    const std::string* data = result.FindString("data");
    std::string png;
    if (!data || !base::Base64Decode(*data, &png)) {
      Finish(std::nullopt);
      return;
    }
    SkBitmap bitmap = gfx::PNGCodec::Decode(base::as_byte_span(png));
    Finish(bitmap.drawsNothing() ? std::nullopt : std::make_optional(std::move(bitmap)));
  }

  // Escape cancels element selection (region selection handles it itself).

  void WatchEscape() {
    content::RenderWidgetHost* widget =
        web_contents()->GetPrimaryMainFrame()->GetRenderWidgetHost();
    if (!widget || escape_widget_) {
      return;
    }
    escape_callback_ =
        base::BindRepeating(&Session::OnKeyPress, base::Unretained(this));
    widget->AddKeyPressEventCallback(escape_callback_);
    escape_widget_ = widget;
  }

  void StopWatchingEscape() {
    if (escape_widget_) {
      escape_widget_->RemoveKeyPressEventCallback(escape_callback_);
      escape_widget_ = nullptr;
    }
  }

  bool OnKeyPress(const input::NativeWebKeyboardEvent& event) {
    if (event.GetType() == blink::WebInputEvent::Type::kRawKeyDown &&
        event.windows_key_code == ui::VKEY_ESCAPE) {
      Send("Overlay.setInspectMode", base::DictValue().Set("mode", "none"), {});
      Finish(std::nullopt);
      return true;  // Consumed: the page never sees this Escape.
    }
    return false;
  }

  // content::WebContentsObserver: cancel if the page goes away.
  void PrimaryPageChanged(content::Page& page) override { Finish(std::nullopt); }
  void WebContentsDestroyed() override { Detach(); }

  std::unique_ptr<image_editor::ScreenshotFlow> flow_;
  scoped_refptr<content::DevToolsAgentHost> agent_host_;
  std::map<int, ResultCallback> pending_;
  int last_id_ = 0;
  std::array<double, 4> box_ = {0, 0, 0, 0};
  raw_ptr<content::RenderWidgetHost> escape_widget_ = nullptr;
  content::RenderWidgetHost::KeyPressEventCallback escape_callback_;
  base::WeakPtrFactory<Session> weak_factory_{this};

  WEB_CONTENTS_USER_DATA_KEY_DECL();
};

WEB_CONTENTS_USER_DATA_KEY_IMPL(Session);

}  // namespace

void Start(content::WebContents* web_contents, Mode mode) {
  if (!web_contents) {
    return;
  }
  // One screenshot at a time per tab: a new one replaces any in progress.
  web_contents->RemoveUserData(Session::UserDataKey());
  Session::CreateForWebContents(web_contents);
  Session::FromWebContents(web_contents)->Begin(mode);
}

}  // namespace nadhr::screenshot
