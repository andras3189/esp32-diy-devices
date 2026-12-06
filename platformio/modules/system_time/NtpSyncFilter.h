#pragma once

#include <stdint.h>

// One NTP exchange result. localUs is the monotonic client time of the reply (t4).
// offsetUs is (server epoch time - client monotonic time), rttUs the network round trip delay.
struct NtpSample {
  int64_t localUs = 0;
  int64_t offsetUs = 0;
  int64_t rttUs = 0;
};

enum class NtpFilterDecision : uint8_t {
  ACCEPTED_INITIAL, // first sample, no model yet
  ACCEPTED,         // passed both RTT and offset consistency checks
  ACCEPTED_STEP,    // offset jump confirmed by consecutive consistent samples
  REJECTED_RTT,     // RTT too high compared to the recent minimum -> likely asymmetric delay
  REJECTED_OFFSET   // offset inconsistent with the model, step not (yet) confirmed
};

// Decides which NTP samples may update the offset model.
//
// The offset error of a sample is at most (rtt - true minimal rtt) / 2 and cannot be measured directly.
// Two independent checks are used:
//  - RTT gate: rtt <= min(rtt of the last RTT_WINDOW_SIZE samples) + RTT_MARGIN_US.
//    The window lets the baseline follow path changes (roaming, reconnect) without callbacks.
//  - Offset gate: |offset - model offset| <= OFFSET_TOLERANCE_US + MAX_DRIFT_PPM * age.
//    Rejects asymmetric samples even when the RTT window has been filled with noisy samples.
// A real offset jump (server time stepped, bad initial sample) is accepted after STEP_CONFIRM_COUNT
// consecutive samples agreeing with each other. Step candidates must not have a higher RTT than the
// last accepted sample (+ margin), so a long period of consistently asymmetric delay cannot cause a step.
class NtpSyncFilter {
public:
  static constexpr uint8_t RTT_WINDOW_SIZE = 8;
  static constexpr int64_t RTT_MARGIN_US = 3000;
  static constexpr int64_t OFFSET_TOLERANCE_US = 3000;
  static constexpr int64_t MAX_DRIFT_PPM = 30;
  static constexpr uint8_t STEP_CONFIRM_COUNT = 3;

  NtpFilterDecision addSample(const NtpSample& sample);

  // Forgets everything (e.g. after switching to another server, which is a different time reference).
  void reset();
  // Forgets the RTT baseline but keeps the offset model (e.g. after a network outage).
  void resetRttWindow();

  bool hasModel() const {
    return _hasModel;
  }
  int64_t getOffsetUs() const {
    return _offsetUs;
  }
  int64_t getLastAcceptLocalUs() const {
    return _lastAcceptLocalUs;
  }
  // Minimum RTT in the window, INT64_MAX if empty.
  int64_t getMinRttUs() const;

private:
  int64_t _rttWindow[RTT_WINDOW_SIZE] = {0};
  uint8_t _rttCount = 0;
  uint8_t _rttNext = 0;

  bool _hasModel = false;
  int64_t _offsetUs = 0;
  int64_t _lastAcceptLocalUs = 0;
  int64_t _lastAcceptRttUs = 0;

  uint8_t _stepCount = 0;
  int64_t _stepOffsetUs = 0;

  void pushRtt(int64_t rttUs);
  void accept(const NtpSample& sample);
};
