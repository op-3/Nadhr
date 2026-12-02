// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/threat_protection/threat_list_updater.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/containers/span.h"
#include "base/files/file_enumerator.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/rand_util.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/task/thread_pool.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "base/values.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "chrome/browser/nadhr/threat_protection/host_list.h"
#include "chrome/browser/nadhr/threat_protection/threat_list_store.h"
#include "chrome/browser/nadhr/threat_protection/tuf_verifier.h"
#include "components/prefs/pref_service.h"
#include "net/base/filename_util.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "services/network/public/cpp/simple_url_loader.h"
#include "services/network/public/mojom/fetch_api.mojom-shared.h"
#include "url/gurl.h"

namespace nadhr::threat_protection {

namespace {

constexpr base::TimeDelta kFirstUpdateDelay = base::Minutes(1);
constexpr base::TimeDelta kUpdateInterval = base::Hours(5);
constexpr size_t kMaxMetadataSize = 512 * 1024;
constexpr size_t kMaxListSize = 64 * 1024 * 1024;
constexpr size_t kMaxLists = 64;
constexpr int kMaxRootRotations = 32;

constexpr net::NetworkTrafficAnnotationTag kTrafficAnnotation =
    net::DefineNetworkTrafficAnnotation("nadhr_threat_list_update", R"(
        semantics {
          sender: "Nadhr threat protection"
          description:
            "Downloads signed threat lists (hostnames of phishing and malware "
            "sites) from the mirror set by the administrator."
          trigger: "Periodically, when the update URL and trusted root are set by policy."
          data: "None. The request contains no user or browsing data."
          destination: OTHER
          destination_other: "The organization's threat-list mirror."
        }
        policy {
          cookies_allowed: NO
          setting: "Set by the NadhrThreatProtectionUpdateUrl policy."
          policy_exception_justification: "Off unless configured by policy."
        })");

// Persisted between updates (in <install dir>/state.json, alongside the
// fields ThreatListStore reads).
struct TrustedVersions {
  int timestamp = 0;
  int snapshot = 0;
  int targets = 0;
};

struct LocalState {
  std::string root_json;  // Newest trusted root, or empty.
  TrustedVersions versions;
};

LocalState ReadLocalState(base::FilePath dir) {
  LocalState state;
  base::ReadFileToStringWithMaxSize(dir.AppendASCII("tuf").AppendASCII("root.json"),
                                    &state.root_json, kMaxMetadataSize);
  std::string text;
  if (base::ReadFileToStringWithMaxSize(dir.AppendASCII("state.json"), &text,
                                        kMaxMetadataSize)) {
    if (std::optional<base::DictValue> dict = base::JSONReader::ReadDict(text, 0)) {
      state.versions.timestamp = dict->FindInt("timestamp_version").value_or(0);
      state.versions.snapshot = dict->FindInt("snapshot_version").value_or(0);
      state.versions.targets = dict->FindInt("targets_version").value_or(0);
    }
  }
  return state;
}

struct Installation {
  std::string root_json;
  TrustedVersions versions;
  // Empty when only the timestamp moved (same lists).
  std::map<std::string, std::string> lists;
  base::DictValue attributions;
  bool new_lists = false;
};

bool WriteAtomically(const base::FilePath& path, std::string_view data) {
  const base::FilePath tmp = path.AddExtensionASCII("tmp");
  return base::WriteFile(tmp, data) && base::ReplaceFile(tmp, path, nullptr);
}

// Writes the verified set. state.json is replaced last, so a crash leaves the
// previous complete set in use.
bool Install(base::FilePath dir, Installation install) {
  if (!base::CreateDirectory(dir.AppendASCII("tuf")) ||
      !WriteAtomically(dir.AppendASCII("tuf").AppendASCII("root.json"), install.root_json)) {
    return false;
  }
  std::string previous_text;
  std::optional<base::DictValue> state;
  if (base::ReadFileToStringWithMaxSize(dir.AppendASCII("state.json"), &previous_text,
                                        kMaxMetadataSize)) {
    state = base::JSONReader::ReadDict(previous_text, 0);
  }
  if (!state) {
    state.emplace();
  }
  const std::string lists_dir = "lists." + base::NumberToString(install.versions.targets);
  if (install.new_lists) {
    const base::FilePath target = dir.AppendASCII(lists_dir);
    base::DeletePathRecursively(target);
    if (!base::CreateDirectory(target)) {
      return false;
    }
    base::ListValue names;
    for (const auto& [name, data] : install.lists) {
      if (!base::WriteFile(target.AppendASCII(name), data)) {
        return false;
      }
      names.Append(name);
    }
    state->Set("lists_dir", lists_dir);
    state->Set("lists", std::move(names));
    state->Set("attributions", std::move(install.attributions));
  }
  state->Set("timestamp_version", install.versions.timestamp);
  state->Set("snapshot_version", install.versions.snapshot);
  state->Set("targets_version", install.versions.targets);
  std::string json;
  if (!base::JSONWriter::Write(*state, &json) ||
      !WriteAtomically(dir.AppendASCII("state.json"), json)) {
    return false;
  }
  // Remove superseded list sets.
  const std::string* current = state->FindString("lists_dir");
  base::FileEnumerator old_sets(dir, false, base::FileEnumerator::DIRECTORIES,
                                FILE_PATH_LITERAL("lists.*"));
  for (base::FilePath path = old_sets.Next(); !path.empty(); path = old_sets.Next()) {
    if (!current || path.BaseName().MaybeAsASCII() != *current) {
      base::DeletePathRecursively(path);
    }
  }
  return true;
}

class Updater {
 public:
  static Updater* Get() {
    static base::NoDestructor<Updater> instance;
    return instance.get();
  }

  void Start() {
    if (started_) {
      return;
    }
    started_ = true;
    timer_.Start(FROM_HERE, kFirstUpdateDelay,
                 base::BindOnce(&Updater::Run, base::Unretained(this)));
  }

 private:
  friend class base::NoDestructor<Updater>;
  using FetchCallback = base::OnceCallback<void(std::optional<std::string>)>;

  Updater() = default;

  void ScheduleNext() {
    // Jitter spreads load on the mirror.
    const base::TimeDelta delay =
        kUpdateInterval + base::RandTimeDeltaUpTo(base::Minutes(60));
    timer_.Start(FROM_HERE, delay, base::BindOnce(&Updater::Run, base::Unretained(this)));
  }

  void Run() {
    PrefService* local_state = g_browser_process->local_state();
    base_url_ = GURL(local_state->GetString(prefs::kThreatProtectionUpdateUrl));
    policy_root_ = local_state->GetString(prefs::kThreatProtectionTrustedRoot);
    if (!base_url_.is_valid() || policy_root_.empty() ||
        !(base_url_.SchemeIsHTTPOrHTTPS() || base_url_.SchemeIsFile())) {
      ScheduleNext();  // Not configured; check again later (policy may change).
      return;
    }
    if (!base::EndsWith(base_url_.path(), "/")) {
      base_url_ = GURL(base_url_.spec() + "/");
    }
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::BEST_EFFORT},
        base::BindOnce(&ReadLocalState, ThreatListStore::InstallDir()),
        base::BindOnce(&Updater::OnLocalState, weak_factory_.GetWeakPtr()));
  }

  void OnLocalState(LocalState state) {
    trusted_ = state.versions;
    // A root persisted after rotation is newer than the policy's, unless the
    // policy now names a different repository (then start from the policy).
    verifier_ = nullptr;
    if (!state.root_json.empty()) {
      verifier_ = TufVerifier::Create(state.root_json, base::Time::Now());
      std::unique_ptr<TufVerifier> policy = TufVerifier::Create(policy_root_, base::Time::Now());
      if (verifier_ && policy && policy->root_version() > verifier_->root_version()) {
        verifier_ = std::move(policy);
      }
    }
    if (!verifier_) {
      verifier_ = TufVerifier::Create(policy_root_, base::Time::Now());
      trusted_ = {};
    }
    if (!verifier_) {
      return Fail();
    }
    rotations_ = 0;
    FetchNextRoot();
  }

  void FetchNextRoot() {
    Fetch("metadata/" + base::NumberToString(verifier_->root_version() + 1) + ".root.json",
          kMaxMetadataSize, base::BindOnce(&Updater::OnRoot, weak_factory_.GetWeakPtr()));
  }

  void OnRoot(std::optional<std::string> data) {
    if (data && ++rotations_ <= kMaxRootRotations) {
      if (!verifier_->UpdateRoot(*data)) {
        return Fail();  // A root that is present but invalid is an attack.
      }
      return FetchNextRoot();
    }
    // No newer root (not found): the chain ends here.
    if (!verifier_->RootIsCurrent()) {
      return Fail();
    }
    Fetch("metadata/timestamp.json", kMaxMetadataSize,
          base::BindOnce(&Updater::OnTimestamp, weak_factory_.GetWeakPtr()));
  }

  void OnTimestamp(std::optional<std::string> data) {
    if (!data || !verifier_->UpdateTimestamp(*data, trusted_.timestamp, trusted_.snapshot)) {
      return Fail();
    }
    Fetch("metadata/" + base::NumberToString(verifier_->snapshot_version()) +
              ".snapshot.json",
          kMaxMetadataSize, base::BindOnce(&Updater::OnSnapshot, weak_factory_.GetWeakPtr()));
  }

  void OnSnapshot(std::optional<std::string> data) {
    if (!data || !verifier_->UpdateSnapshot(*data, trusted_.targets)) {
      return Fail();
    }
    Fetch("metadata/" + base::NumberToString(verifier_->targets_version()) + ".targets.json",
          kMaxMetadataSize, base::BindOnce(&Updater::OnTargets, weak_factory_.GetWeakPtr()));
  }

  void OnTargets(std::optional<std::string> data) {
    if (!data || !verifier_->UpdateTargets(*data)) {
      return Fail();
    }
    install_ = Installation();
    install_.root_json = verifier_->root_json();
    install_.versions = {verifier_->timestamp_version(), verifier_->snapshot_version(),
                         verifier_->targets_version()};
    if (verifier_->targets_version() == trusted_.targets) {
      return Finish();  // Same lists; only the newer metadata versions are kept.
    }
    FetchTarget("index.json", kMaxMetadataSize,
                base::BindOnce(&Updater::OnIndex, weak_factory_.GetWeakPtr()));
  }

  void FetchTarget(const std::string& name, size_t max_size, FetchCallback callback) {
    std::optional<TufVerifier::TargetInfo> info = verifier_->GetTarget(name);
    if (!info || static_cast<size_t>(info->length) > max_size) {
      return std::move(callback).Run(std::nullopt);
    }
    Fetch("targets/" + info->sha256_hex + "." + name, max_size,
          base::BindOnce(
              [](TufVerifier::TargetInfo info, FetchCallback callback,
                 std::optional<std::string> data) {
                if (data && !TufVerifier::TargetMatches(info, *data)) {
                  data.reset();  // Wrong length or hash: never used.
                }
                std::move(callback).Run(std::move(data));
              },
              *info, std::move(callback)));
  }

  void OnIndex(std::optional<std::string> data) {
    std::optional<base::DictValue> index =
        data ? base::JSONReader::ReadDict(*data, 0) : std::nullopt;
    const base::ListValue* lists = index ? index->FindList("lists") : nullptr;
    if (!lists || lists->size() > kMaxLists) {
      return Fail();
    }
    pending_.clear();
    for (const base::Value& name : *lists) {
      // Plain list file names only (they become file names on disk).
      if (!name.is_string() || !base::EndsWith(name.GetString(), ".ntpl") ||
          name.GetString().find_first_of("/\\:") != std::string::npos ||
          name.GetString().starts_with(".")) {
        return Fail();
      }
      pending_.push_back(name.GetString());
    }
    if (const base::DictValue* attributions = index->FindDict("attributions")) {
      install_.attributions = attributions->Clone();
    }
    install_.new_lists = true;
    FetchNextList();
  }

  void FetchNextList() {
    if (pending_.empty()) {
      return Finish();
    }
    const std::string name = pending_.back();
    FetchTarget(name, kMaxListSize,
                base::BindOnce(&Updater::OnList, weak_factory_.GetWeakPtr(), name));
  }

  void OnList(std::string name, std::optional<std::string> data) {
    if (!data || !HostList::Parse(base::as_byte_span(*data))) {
      return Fail();
    }
    install_.lists[name] = std::move(*data);
    pending_.pop_back();
    FetchNextList();
  }

  void Finish() {
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::BEST_EFFORT},
        base::BindOnce(&Install, ThreatListStore::InstallDir(), std::move(install_)),
        base::BindOnce(&Updater::OnInstalled, weak_factory_.GetWeakPtr()));
  }

  void OnInstalled(bool ok) {
    if (ok) {
      ThreatListStore::Get()->Reload();
    }
    verifier_.reset();
    ScheduleNext();
  }

  void Fail() {
    // Keep the installed lists; try again at the next interval.
    verifier_.reset();
    pending_.clear();
    ScheduleNext();
  }

  void Fetch(const std::string& relative, size_t max_size, FetchCallback callback) {
    const GURL url = base_url_.Resolve(relative);
    if (url.SchemeIsFile()) {
      base::FilePath path;
      if (!net::FileURLToFilePath(url, &path)) {
        return std::move(callback).Run(std::nullopt);
      }
      base::ThreadPool::PostTaskAndReplyWithResult(
          FROM_HERE, {base::MayBlock(), base::TaskPriority::BEST_EFFORT},
          base::BindOnce(
              [](base::FilePath path, size_t max_size) -> std::optional<std::string> {
                std::string data;
                if (!base::ReadFileToStringWithMaxSize(path, &data, max_size)) {
                  return std::nullopt;
                }
                return data;
              },
              path, max_size),
          std::move(callback));
      return;
    }
    auto request = std::make_unique<network::ResourceRequest>();
    request->url = url;
    request->credentials_mode = network::mojom::CredentialsMode::kOmit;
    loader_ = network::SimpleURLLoader::Create(std::move(request), kTrafficAnnotation);
    loader_->DownloadToString(
        g_browser_process->shared_url_loader_factory().get(),
        base::BindOnce(
            [](FetchCallback callback, std::optional<std::string> body) {
              std::move(callback).Run(std::move(body));
            },
            std::move(callback)),
        max_size);
  }

  bool started_ = false;
  base::OneShotTimer timer_;
  GURL base_url_;
  std::string policy_root_;
  TrustedVersions trusted_;
  std::unique_ptr<TufVerifier> verifier_;
  int rotations_ = 0;
  Installation install_;
  std::vector<std::string> pending_;
  std::unique_ptr<network::SimpleURLLoader> loader_;
  base::WeakPtrFactory<Updater> weak_factory_{this};
};

}  // namespace

void StartThreatListUpdates() {
  Updater::Get()->Start();
}

}  // namespace nadhr::threat_protection
