#include "HighPrecisionTimeModule.h"

#include <string.h>
#include <time.h>

#ifndef DEBUG_NTP
#define DEBUG_NTP 0
#endif

static constexpr int64_t MIN_VALID_UNIX_US = 1000000000LL * 1000000LL;
static constexpr uint64_t NTP_UNIX_EPOCH_DIFF = 2208988800ULL;

namespace {

#if DEBUG_NTP == 1
const char* decisionName(NtpFilterDecision decision) {
  switch (decision) {
  case NtpFilterDecision::ACCEPTED_INITIAL:
    return "accepted (initial)";
  case NtpFilterDecision::ACCEPTED:
    return "accepted";
  case NtpFilterDecision::ACCEPTED_STEP:
    return "accepted (step)";
  case NtpFilterDecision::REJECTED_RTT:
    return "rejected (rtt)";
  case NtpFilterDecision::REJECTED_OFFSET:
    return "rejected (offset)";
  default:
    return "?";
  }
}
#endif

bool isAccepted(NtpFilterDecision decision) {
  return decision == NtpFilterDecision::ACCEPTED_INITIAL || decision == NtpFilterDecision::ACCEPTED ||
         decision == NtpFilterDecision::ACCEPTED_STEP;
}

void writeUint32Be(uint8_t* out, uint32_t value) {
  out[0] = static_cast<uint8_t>((value >> 24) & 0xFF);
  out[1] = static_cast<uint8_t>((value >> 16) & 0xFF);
  out[2] = static_cast<uint8_t>((value >> 8) & 0xFF);
  out[3] = static_cast<uint8_t>(value & 0xFF);
}

} // namespace

HighPrecisionTimeModule::HighPrecisionTimeModule(
    PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger)
    : _preferences(preferences), _timeProvider(timeProvider), _logger(logger) {}

void HighPrecisionTimeModule::setup(bool isAPMode) {
  loadFromPreferences();
  if (isAPMode || !_config.enabled) {
    return;
  }
  if (_config.server[0] == '\0') {
    _logger.warn("NTP High Precision sync enabled, but no server configured\n");
    return;
  }

  _logger.info("NTP High Precision sync enabled, server: %s\n", _config.server);
  _isRunning = true;
  startSyncTask();
}

void HighPrecisionTimeModule::loadFromPreferences() {
  _preferences.begin("ntp", true);
  _config.enabled = _preferences.getUChar("hpEnabled", 0) != 0;
  char server[65] = "";
  size_t serverRead = _preferences.getBytes("hpServer", server, sizeof(server) - 1);
  _preferences.end();

  if (serverRead > 0) {
    strncpy(_config.server, server, sizeof(_config.server) - 1);
    _config.server[sizeof(_config.server) - 1] = '\0';
  }
}

// ---------------------------------------------------------------------------
// Sync (runs in the sync task)
// ---------------------------------------------------------------------------

uint32_t HighPrecisionTimeModule::runSyncIteration() {
  setSyncInProgress(true, 0);

  bool hasSample = false;
  uint32_t serverIp = 0;
  NtpSample best;
  // Only the first failure of a series is logged: during an outage the retries would flood the log
  bool logFailure = _consecutiveFailures == 0;
  if (!resolveHost(_config.server, serverIp) || serverIp == 0) {
    if (logFailure) {
      _logger.warn("NTP DNS resolve failed for %s, further errors are not logged until it recovers\n", _config.server);
    }
  } else if (!openNtpSocket()) {
    if (logFailure) {
      _logger.error("NTP socket open failed, further errors are not logged until it recovers\n");
    }
  } else {
    hasSample = runBurst(serverIp, best);
    closeNtpSocket();
    if (!hasSample && logFailure) {
      _logger.warn("NTP no reply from %s, further errors are not logged until it recovers\n", _config.server);
    }
  }

  if (hasSample && _consecutiveFailures > 0) {
    _logger.info("NTP recovered, reply received from %s\n", _config.server);
  }
  uint32_t nextDelayMs = hasSample ? onBurstCompleted(serverIp, best) : onBurstFailed();
  setSyncInProgress(false, nextDelayMs);
  return nextDelayMs;
}

bool HighPrecisionTimeModule::runBurst(uint32_t targetIp, NtpSample& outBest) {
  outBest.rttUs = INT64_MAX;
  for (uint8_t i = 0; i < SAMPLES_PER_SYNC; ++i) {
    if (i > 0) {
      _timeProvider.delay(SAMPLE_GAP_MS);
    }
    NtpSample sample;
    if (querySample(targetIp, sample) && sample.rttUs < outBest.rttUs) {
      outBest = sample;
    }
  }
  return outBest.rttUs != INT64_MAX;
}

bool HighPrecisionTimeModule::querySample(uint32_t targetIp, NtpSample& outSample) {
  uint8_t request[NTP_PACKET_SIZE];
  memset(request, 0, sizeof(request));
  request[0] = 0x23; // LI=0, Version=4, Mode=3 (Client)

  // Transmit timestamp is only used as a nonce: the server echoes it back in the origin timestamp field
  uint8_t* nonce = &request[40];
  writeUint32Be(nonce, ++_requestSeq);
  writeUint32Be(nonce + 4, static_cast<uint32_t>(_timeProvider.monotonicUs()));

  int64_t t1Us = 0;
  if (!ntpSend(targetIp, request, sizeof(request), t1Us)) {
    return false;
  }

  const int64_t deadlineUs = t1Us + static_cast<int64_t>(PACKET_TIMEOUT_MS) * 1000LL;
  uint8_t reply[NTP_PACKET_SIZE];
  while (true) {
    int64_t remainingUs = deadlineUs - _timeProvider.monotonicUs();
    if (remainingUs <= 0) {
      return false;
    }

    int64_t t4Us = 0;
    int len = ntpReceive(reply, sizeof(reply), static_cast<uint32_t>((remainingUs + 999) / 1000), t4Us);
    if (len <= 0) {
      return false; // timeout or socket error
    }
    if (len < static_cast<int>(sizeof(reply)) || memcmp(&reply[24], nonce, 8) != 0) {
      continue; // short packet or late reply to an earlier request
    }

    uint8_t li = (reply[0] >> 6) & 0x03;
    uint8_t mode = reply[0] & 0x07;
    uint8_t stratum = reply[1];
    if (li == 3 || mode != 4 || stratum == 0 || stratum >= 16) {
      return false; // unsynchronized server or Kiss-o'-Death
    }

    int64_t t2Us = ntpBytesToUnixUs(&reply[32]);
    int64_t t3Us = ntpBytesToUnixUs(&reply[40]);
    if (t2Us < MIN_VALID_UNIX_US || t3Us < t2Us) {
      return false;
    }

    int64_t rttUs = (t4Us - t1Us) - (t3Us - t2Us);
    if (rttUs < 0) {
      return false;
    }

    outSample.localUs = t4Us;
    outSample.rttUs = rttUs;
    outSample.offsetUs = ((t2Us - t1Us) + (t3Us - t4Us)) / 2;
    return true;
  }
}

uint32_t HighPrecisionTimeModule::onBurstCompleted(uint32_t serverIp, const NtpSample& best) {
  _consecutiveFailures = 0;

  bool hadModel = _filter.hasModel();
  int64_t previousOffsetUs = _filter.getOffsetUs();
  NtpFilterDecision decision = _filter.addSample(best);
  bool accepted = isAccepted(decision);
  int64_t offsetUs = _filter.getOffsetUs();
  int64_t syncTimeUs = best.localUs + offsetUs;

  lockState();
  _hasLastSyncRtt = true;
  _lastSyncRttUs = best.rttUs;
  if (accepted) {
    _hasOffset = true;
    _offsetUs = offsetUs;
    _hasLastSuccessSync = true;
    _lastSuccessSyncUs = syncTimeUs;
    _lastSyncServerIp = serverIp;
    if (hadModel) {
      _hasLastSyncOffset = true;
      _lastSyncOffsetUs = offsetUs - previousOffsetUs;
    }
  }
  unlockState();

#if DEBUG_NTP == 1
  double offsetDiffMs = hadModel ? (best.offsetUs - previousOffsetUs) / 1000.0 : 0.0;
  _logger.debug("NTP %s: rtt=%.2f ms (min %.2f ms), offset diff=%.2f ms\n",
                decisionName(decision),
                best.rttUs / 1000.0,
                _filter.getMinRttUs() / 1000.0,
                offsetDiffMs);
#endif

  if (decision == NtpFilterDecision::ACCEPTED_INITIAL) {
    time_t currentSec = static_cast<time_t>(syncTimeUs / 1000000LL);
    struct tm timeinfo;
    gmtime_r(&currentSec, &timeinfo);
    // strftime into a local buffer: asctime() uses a static buffer shared with other tasks
    char timeBuf[32];
    strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d %H:%M:%S", &timeinfo);
    _logger.info("NTP High Precision time (UTC): %s\n", timeBuf);
  }

  if (!accepted) {
    return FAST_SYNC_INTERVAL_MS;
  }
  if (_acceptedCount < FAST_SYNC_ACCEPT_COUNT) {
    _acceptedCount++;
  }
  return _acceptedCount < FAST_SYNC_ACCEPT_COUNT ? FAST_SYNC_INTERVAL_MS : SYNC_INTERVAL_MS;
}

uint32_t HighPrecisionTimeModule::onBurstFailed() {
  if (_consecutiveFailures < UINT8_MAX) {
    _consecutiveFailures++;
  }
  if (_consecutiveFailures == 2) {
    // Probably a network outage: the path may differ after reconnecting, start with a fresh baseline
    _filter.resetRttWindow();
    _acceptedCount = 0;
  }
  return _consecutiveFailures <= MAX_FAST_FAILURE_RETRIES ? FAILURE_RETRY_MS : FAILURE_BACKOFF_MS;
}

void HighPrecisionTimeModule::setSyncInProgress(bool inProgress, uint32_t nextDelayMs) {
  int64_t nextSyncMonoUs = _timeProvider.monotonicUs() + static_cast<int64_t>(nextDelayMs) * 1000LL;
  lockState();
  _syncInProgress = inProgress;
  if (!inProgress) {
    _hasNextSync = true;
    _nextSyncMonoUs = nextSyncMonoUs;
  }
  unlockState();
}

// ---------------------------------------------------------------------------
// Offset and status
// ---------------------------------------------------------------------------

bool HighPrecisionTimeModule::getEpochOffsetUs(int64_t& outOffsetUs) const {
  lockState();
  bool hasOffset = _hasOffset;
  int64_t offsetUs = _offsetUs;
  unlockState();
  if (hasOffset) {
    outOffsetUs = offsetUs;
  }
  return hasOffset;
}

bool HighPrecisionTimeModule::isRunning() const {
  return _isRunning;
}

const char* HighPrecisionTimeModule::getServer() const {
  return _config.server;
}

bool HighPrecisionTimeModule::hasLastSuccessSync() const {
  lockState();
  bool result = _hasLastSuccessSync;
  unlockState();
  return result;
}

int64_t HighPrecisionTimeModule::getLastSuccessSyncUs() const {
  lockState();
  int64_t result = _lastSuccessSyncUs;
  unlockState();
  return result;
}

bool HighPrecisionTimeModule::isSyncInProgress() const {
  lockState();
  bool result = _syncInProgress;
  unlockState();
  return result;
}

bool HighPrecisionTimeModule::getNextSyncInMs(unsigned long& outMs) const {
  if (!_isRunning) {
    return false;
  }

  lockState();
  bool inProgress = _syncInProgress;
  bool hasNextSync = _hasNextSync;
  int64_t nextSyncMonoUs = _nextSyncMonoUs;
  unlockState();

  if (inProgress) {
    return false;
  }
  if (!hasNextSync) {
    outMs = 0; // sync task is about to run the first burst
    return true;
  }
  int64_t remainingUs = nextSyncMonoUs - _timeProvider.monotonicUs();
  outMs = remainingUs > 0 ? static_cast<unsigned long>(remainingUs / 1000LL) : 0UL;
  return true;
}

bool HighPrecisionTimeModule::hasLastSyncServerIp() const {
  return getLastSyncServerIp() != 0;
}

uint32_t HighPrecisionTimeModule::getLastSyncServerIp() const {
  lockState();
  uint32_t result = _lastSyncServerIp;
  unlockState();
  return result;
}

bool HighPrecisionTimeModule::hasLastSyncRtt() const {
  lockState();
  bool result = _hasLastSyncRtt;
  unlockState();
  return result;
}

int64_t HighPrecisionTimeModule::getLastSyncRttUs() const {
  lockState();
  int64_t result = _lastSyncRttUs;
  unlockState();
  return result;
}

bool HighPrecisionTimeModule::hasLastSyncOffset() const {
  lockState();
  bool result = _hasLastSyncOffset;
  unlockState();
  return result;
}

int64_t HighPrecisionTimeModule::getLastSyncOffsetUs() const {
  lockState();
  int64_t result = _lastSyncOffsetUs;
  unlockState();
  return result;
}

int64_t HighPrecisionTimeModule::ntpBytesToUnixUs(const uint8_t* b) {
  uint32_t ntpSec = (static_cast<uint32_t>(b[0]) << 24) |
                    (static_cast<uint32_t>(b[1]) << 16) |
                    (static_cast<uint32_t>(b[2]) << 8) |
                    static_cast<uint32_t>(b[3]);
  uint32_t ntpFrac = (static_cast<uint32_t>(b[4]) << 24) |
                     (static_cast<uint32_t>(b[5]) << 16) |
                     (static_cast<uint32_t>(b[6]) << 8) |
                     static_cast<uint32_t>(b[7]);

  // NTP era 1 starts in 2036: timestamps with MSB = 0 belong to era 1
  uint64_t fullNtpSec = (ntpSec < 0x80000000U) ? (static_cast<uint64_t>(ntpSec) + 0x100000000ULL) : static_cast<uint64_t>(ntpSec);
  int64_t unixSec = static_cast<int64_t>(fullNtpSec - NTP_UNIX_EPOCH_DIFF);
  int64_t usec = static_cast<int64_t>((static_cast<uint64_t>(ntpFrac) * 1000000ULL) >> 32);
  return unixSec * 1000000LL + usec;
}
