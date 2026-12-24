#pragma once

// Shared Grimmory stats-import plumbing, extracted from
// GrimmorySyncActivity.cpp so the sleep-time sync (GrimmorySleepSync) folds
// imported remote reading sessions into local reading stats exactly like the
// foreground "Sync Now" flow does. See the threshold notes on
// applyImportedGrimmorySession below.

#include <activities/reader/BookReadingStats.h>
#include <activities/reader/GlobalReadingStats.h>
#include <activities/reader/ReadingStatsUtils.h>

#include <GrimmorySyncEngine.h>

// Folds one imported Grimmory reading session into local per-book and
// all-time reading stats, mirroring the thresholds EpubReaderActivity::
// onExit() uses for a live session (see EpubReaderActivity.cpp:2342-2435):
// sessions under 10s don't count at all, under 60s don't bump the session
// count, and only a 120s+ session can move startDate. Unlike the live path,
// startDate here takes the *earliest* qualifying date seen (local or
// imported) rather than "first one ever recorded" — an imported session can
// predate every local session already on file (e.g. a book read on
// Grimmory's web reader before ever being opened on this device), and
// dropping that history because a later startDate is already set would
// misreport when the book was actually started. This min() reduction is
// commutative, so it gives the correct result regardless of what order
// sessions are folded in. finishedDate/isCompleted are intentionally left
// untouched: the remote session schema has no equivalent "finished" signal.
inline void applyImportedGrimmorySession(BookReadingStats& stats, GlobalReadingStats& globalStats,
                                         const GrimmoryRemoteReadingSession& session) {
  if (session.durationSeconds < 10) return;

  stats.totalReadingSeconds += session.durationSeconds;
  globalStats.totalReadingSeconds += session.durationSeconds;

  if (session.durationSeconds >= 60) {
    stats.sessionCount++;
    globalStats.totalSessions++;
  }

  ReadingStatsDateTime localStart;
  if (readingStatsDateTimeFromUtcEpoch(session.startTime, localStart)) {
    stats.recordReadingSpan(localStart, session.durationSeconds);
    globalStats.recordReadingSpan(localStart, session.durationSeconds);

    if (session.durationSeconds >= 120 && !stats.startDateManual &&
        (!stats.startDate.isValid() || compareReadingStatsDate(localStart.date, stats.startDate) < 0)) {
      stats.startDate = localStart.date;
    }
  }
}
