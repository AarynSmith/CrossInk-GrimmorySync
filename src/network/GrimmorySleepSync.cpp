#include "GrimmorySleepSync.h"

#include <Epub.h>
#include <Logging.h>

#include <algorithm>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

#include "CrossPointSettings.h"
#include "GrimmoryCredentialStore.h"
#include "GrimmoryStatsImport.h"
#include "GrimmorySyncEngine.h"
#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/GlobalReadingStats.h"

namespace {
constexpr char EPUB_CACHE_DIR[] = "/.crosspoint";
constexpr const char* TAG = "GrimmorySLP";
}  // namespace

void GrimmorySleepSync::run(bool (*ensureConnected)()) {
  if (!GRIMMORY_STORE.getSyncOnSleep()) return;
  if (!GRIMMORY_STORE.hasCredentials() || GRIMMORY_STORE.getBaseUrl().empty()) {
    LOG_INF(TAG, "Sleep sync skipped: no Grimmory credentials configured");
    return;
  }

  RECENT_BOOKS.loadFromFile();
  const auto& books = RECENT_BOOKS.getBooks();
  std::vector<std::string> paths;
  paths.reserve(books.size());
  std::transform(books.begin(), books.end(), std::back_inserter(paths),
                 [](const RecentBook& book) { return book.path; });
  if (paths.empty()) {
    LOG_INF(TAG, "Sleep sync skipped: no recent books");
    return;
  }

  if (ensureConnected && !ensureConnected()) {
    LOG_INF(TAG, "Sleep sync skipped: Wi-Fi join failed");
    return;
  }

  // Same stats plumbing as GrimmorySyncActivity::performSync(): accumulate
  // imported sessions per book (keyed by cache path) and save each stats file
  // once, only when reading-stats tracking is enabled.
  const bool trackStats = SETTINGS.shouldTrackReadingStats();
  std::unordered_map<std::string, BookReadingStats> bookStatsByCachePath;
  GlobalReadingStats globalStats = trackStats ? GlobalReadingStats::load() : GlobalReadingStats{};
  bool globalStatsDirty = false;

  const auto onImportedSession = [&](const std::string& bookPath, const GrimmoryRemoteReadingSession& session) {
    if (!trackStats) return;
    const std::string cachePath = Epub::cachePathForFilePath(bookPath, EPUB_CACHE_DIR);
    auto it = bookStatsByCachePath.find(cachePath);
    if (it == bookStatsByCachePath.end()) {
      it = bookStatsByCachePath.emplace(cachePath, BookReadingStats::load(cachePath)).first;
    }
    applyImportedGrimmorySession(it->second, globalStats, session);
    globalStatsDirty = true;
  };

  // resolveSingleBookProgress=false: no single book is "open" at sleep time,
  // so there is no local/remote progress dialog to reconcile — sessions and
  // progress push for every recent book, like the all-books "Sync Now" pass.
  const auto summary = GrimmorySyncEngine::runSync(paths, /*resolveSingleBookProgress=*/false, onImportedSession);

  for (const auto& [cachePath, stats] : bookStatsByCachePath) {
    stats.save(cachePath);
  }
  if (globalStatsDirty) {
    globalStats.save();
  }

  if (!summary.succeeded()) {
    LOG_ERR(TAG, "Sleep sync failed: %s", GrimmoryApiClient::errorString(summary.loginError));
    return;
  }
  LOG_INF(TAG,
          "Sleep sync done: %d book(s) matched, %d session(s) synced, %d failed, %d progress push failed, "
          "%d session(s) imported",
          summary.booksMatched, summary.sessionsSynced, summary.sessionsFailed, summary.progressPushFailed,
          summary.remoteSessionsImported);
}
