#pragma once

namespace GrimmorySleepSync {
/**
 * Headless "Sync to Grimmory" pass, run once after the reader has closed and
 * the sleep screen has been drawn — the Grimmory counterpart to KOReader's
 * "Sync on Sleep" (SleepBookSync). Enabled from Settings' "Sync on Sleep"
 * toggle (GrimmoryCredentialStore::getSyncOnSleep()) and only does anything
 * when credentials and a server URL are configured. Syncs every book in
 * RecentBooksStore (the "Sync Now" scope — no single-book progress dialog at
 * bedtime), folds imported remote sessions into local reading stats via
 * applyImportedGrimmorySession, and logs the outcome instead of showing UI.
 *
 * The caller supplies Wi-Fi setup, mirroring SleepBookSync::run: the join
 * happens after reader teardown (connectForSleepSync in main.cpp), and a
 * connection the caller already had is reused rather than re-joined.
 */
void run(bool (*ensureConnected)());
}  // namespace GrimmorySleepSync
