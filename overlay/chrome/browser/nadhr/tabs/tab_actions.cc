// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/tabs/tab_actions.h"

#include <string>

#include "base/memory/weak_ptr.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/performance_manager/public/user_tuning/user_tuning_utils.h"
#include "chrome/browser/resource_coordinator/lifecycle_unit_state.mojom-shared.h"
#include "components/performance_manager/public/graph/page_node.h"
#include "components/performance_manager/public/performance_manager.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/clipboard/scoped_clipboard_writer.h"
#include "url/gurl.h"

namespace nadhr {

void CopyTabUrls(const std::vector<content::WebContents*>& tabs) {
  std::u16string text;
  for (content::WebContents* contents : tabs) {
    if (!contents) {
      continue;
    }
    const GURL& url = contents->GetLastCommittedURL();
    if (!url.is_valid() || url.is_empty()) {
      continue;
    }
    if (!text.empty()) {
      text += u"\n";
    }
    text += base::UTF8ToUTF16(url.spec());
  }
  if (text.empty()) {
    return;
  }
  ui::ScopedClipboardWriter(ui::ClipboardBuffer::kCopyPaste).WriteText(text);
}

void SuspendTabs(const std::vector<content::WebContents*>& tabs) {
  for (content::WebContents* contents : tabs) {
    if (!contents) {
      continue;
    }
    base::WeakPtr<performance_manager::PageNode> page =
        performance_manager::PerformanceManager::GetPrimaryPageNodeForWebContents(
            contents);
    if (page) {
      // Eligibility is checked by PageDiscardingHelper; a tab the user just
      // left may be suspended (no minimum time in the background).
      performance_manager::user_tuning::DiscardPage(
          page.get(), ::mojom::LifecycleUnitDiscardReason::PROACTIVE,
          /*ignore_minimum_time_in_background=*/true);
    }
  }
}

}  // namespace nadhr
