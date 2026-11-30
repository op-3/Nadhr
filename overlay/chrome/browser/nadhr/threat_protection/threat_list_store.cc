// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/threat_protection/threat_list_store.h"

#include <utility>

#include "base/containers/span.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/no_destructor.h"
#include "base/base_paths.h"
#include "base/path_service.h"
#include "base/strings/string_util.h"
#include "base/task/thread_pool.h"
#include "base/values.h"
#include "chrome/common/chrome_paths.h"

namespace nadhr::threat_protection {

namespace {

constexpr char kInstallDirName[] = "Nadhr Threat Protection";
constexpr size_t kMaxStateSize = 1 << 20;   // 1 MiB.
constexpr size_t kMaxListSize = 64 << 20;   // 64 MiB (8 million hosts).
constexpr size_t kMaxLists = 64;

// A plain file name inside the install dir: no separators, no "..".
bool IsPlainName(std::string_view name) {
  return !name.empty() && name.size() <= 128 && name != "." && name != ".." &&
         name.find_first_of("/\\:") == std::string_view::npos &&
         base::IsStringASCII(name);
}

}  // namespace

// static
ThreatListStore* ThreatListStore::Get() {
  static base::NoDestructor<ThreatListStore> instance;
  return instance.get();
}

// static
base::FilePath ThreatListStore::InstallDir() {
  base::FilePath user_data;
  if (!base::PathService::Get(chrome::DIR_USER_DATA, &user_data)) {
    return base::FilePath();
  }
  return user_data.AppendASCII(kInstallDirName);
}

// static
base::FilePath ThreatListStore::BundledDir() {
  base::FilePath module_dir;
  if (!base::PathService::Get(base::DIR_MODULE, &module_dir)) {
    return base::FilePath();
  }
  return module_dir.AppendASCII("nadhr_threat_lists");
}

// static
std::vector<ThreatListStore::Entry> ThreatListStore::ReadInstalled(
    const base::FilePath& dir) {
  std::vector<Entry> result;
  std::string state_text;
  if (dir.empty() ||
      !base::ReadFileToStringWithMaxSize(dir.AppendASCII("state.json"), &state_text,
                                         kMaxStateSize)) {
    return result;  // Nothing installed yet.
  }
  std::optional<base::DictValue> state = base::JSONReader::ReadDict(state_text, 0);
  if (!state) {
    return result;
  }
  const std::string* lists_dir = state->FindString("lists_dir");
  const base::ListValue* lists = state->FindList("lists");
  const base::DictValue* attributions = state->FindDict("attributions");
  if (!lists_dir || !lists || !IsPlainName(*lists_dir) ||
      !base::StartsWith(*lists_dir, "lists.")) {
    return result;
  }
  for (const base::Value& name_value : *lists) {
    if (result.size() >= kMaxLists || !name_value.is_string()) {
      break;
    }
    const std::string& name = name_value.GetString();
    if (!IsPlainName(name) || !base::EndsWith(name, ".ntpl")) {
      continue;
    }
    std::string data;
    if (!base::ReadFileToStringWithMaxSize(
            dir.AppendASCII(*lists_dir).AppendASCII(name), &data, kMaxListSize)) {
      continue;
    }
    std::optional<HostList> list = HostList::Parse(base::as_byte_span(data));
    if (!list) {
      continue;  // The updater only installs valid lists; skip anything else.
    }
    const std::string* attribution = attributions ? attributions->FindString(name) : nullptr;
    result.push_back({name, std::move(*list), attribution ? *attribution : std::string()});
  }
  return result;
}

ThreatListStore::ThreatListStore() = default;
ThreatListStore::~ThreatListStore() = default;

void ThreatListStore::EnsureLoaded() {
  if (!loaded_ && !loading_) {
    Reload();
  }
}

void ThreatListStore::Reload() {
  loading_ = true;
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE,
      {base::MayBlock(), base::TaskPriority::USER_VISIBLE,
       base::TaskShutdownBehavior::CONTINUE_ON_SHUTDOWN},
      base::BindOnce(
          [](base::FilePath installed, base::FilePath bundled) {
            std::vector<Entry> lists = ReadInstalled(installed);
            return lists.empty() ? ReadInstalled(bundled) : std::move(lists);
          },
          InstallDir(), BundledDir()),
      base::BindOnce(&ThreatListStore::OnLoaded, weak_factory_.GetWeakPtr()));
}

void ThreatListStore::OnLoaded(std::vector<Entry> lists) {
  lists_ = std::move(lists);
  loaded_ = true;
  loading_ = false;
  std::vector<base::OnceClosure> callbacks;
  callbacks.swap(on_loaded_);
  for (base::OnceClosure& callback : callbacks) {
    std::move(callback).Run();
  }
}

void ThreatListStore::RunWhenLoaded(base::OnceClosure callback) {
  if (loaded_) {
    std::move(callback).Run();
    return;
  }
  on_loaded_.push_back(std::move(callback));
  EnsureLoaded();
}

std::optional<ThreatMatch> ThreatListStore::Match(std::string_view host) const {
  for (const Entry& entry : lists_) {
    if (std::optional<std::string> hit = entry.list.Match(host)) {
      return ThreatMatch{entry.name, std::move(*hit), entry.attribution};
    }
  }
  return std::nullopt;
}

}  // namespace nadhr::threat_protection
