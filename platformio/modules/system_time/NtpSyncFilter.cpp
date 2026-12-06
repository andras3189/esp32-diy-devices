#include "NtpSyncFilter.h"

#include <limits.h>

namespace {

int64_t absDiff(int64_t a, int64_t b) {
  return a >= b ? a - b : b - a;
}

} // namespace

NtpFilterDecision NtpSyncFilter::addSample(const NtpSample& sample) {
  pushRtt(sample.rttUs);

  if (!_hasModel) {
    accept(sample);
    return NtpFilterDecision::ACCEPTED_INITIAL;
  }

  if (sample.rttUs > getMinRttUs() + RTT_MARGIN_US) {
    // A noisy sample does not break a pending step confirmation sequence
    return NtpFilterDecision::REJECTED_RTT;
  }

  int64_t ageUs = sample.localUs - _lastAcceptLocalUs;
  if (ageUs < 0) {
    ageUs = 0;
  }
  int64_t toleranceUs = OFFSET_TOLERANCE_US + ageUs * MAX_DRIFT_PPM / 1000000LL;
  if (absDiff(sample.offsetUs, _offsetUs) <= toleranceUs) {
    accept(sample);
    return NtpFilterDecision::ACCEPTED;
  }

  if (sample.rttUs > _lastAcceptRttUs + RTT_MARGIN_US) {
    return NtpFilterDecision::REJECTED_OFFSET; // not reliable enough to be a step candidate
  }
  if (_stepCount > 0 && absDiff(sample.offsetUs, _stepOffsetUs) <= OFFSET_TOLERANCE_US) {
    _stepCount++;
  } else {
    _stepCount = 1;
  }
  _stepOffsetUs = sample.offsetUs;

  if (_stepCount >= STEP_CONFIRM_COUNT) {
    accept(sample);
    return NtpFilterDecision::ACCEPTED_STEP;
  }
  return NtpFilterDecision::REJECTED_OFFSET;
}

void NtpSyncFilter::reset() {
  resetRttWindow();
  _hasModel = false;
  _offsetUs = 0;
  _lastAcceptLocalUs = 0;
  _lastAcceptRttUs = 0;
  _stepCount = 0;
  _stepOffsetUs = 0;
}

void NtpSyncFilter::resetRttWindow() {
  _rttCount = 0;
  _rttNext = 0;
}

int64_t NtpSyncFilter::getMinRttUs() const {
  int64_t minRtt = INT64_MAX;
  for (uint8_t i = 0; i < _rttCount; ++i) {
    if (_rttWindow[i] < minRtt) {
      minRtt = _rttWindow[i];
    }
  }
  return minRtt;
}

void NtpSyncFilter::pushRtt(int64_t rttUs) {
  _rttWindow[_rttNext] = rttUs;
  _rttNext = static_cast<uint8_t>((_rttNext + 1) % RTT_WINDOW_SIZE);
  if (_rttCount < RTT_WINDOW_SIZE) {
    _rttCount++;
  }
}

void NtpSyncFilter::accept(const NtpSample& sample) {
  _hasModel = true;
  _offsetUs = sample.offsetUs;
  _lastAcceptLocalUs = sample.localUs;
  _lastAcceptRttUs = sample.rttUs;
  _stepCount = 0;
}
