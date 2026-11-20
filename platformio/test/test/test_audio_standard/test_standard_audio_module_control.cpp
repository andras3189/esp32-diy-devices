#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "StandardAudioModuleTestFixture.h"
#include "TestableStandardAudioModule.h"

// Main loop & control tests (loop, volume ramping, priority scheduling, pause/resume/stop, decoder selection)
class StandardAudioModuleControlTest : public StandardAudioModuleTestBase {};

TEST_P(StandardAudioModuleControlTest, TargetVolumeChange_GraduallyRampsActualVolumeInLoop) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.setup();

  // Default volume after setup() is 5, volumeChangeDurationMs is 100 ms
  EXPECT_EQ(module.getVolume(0), 5U);
  EXPECT_EQ(module.getActualVolume(0), 5U);

  module.setVolume(85, 0);
  EXPECT_EQ(module.getVolume(0), 85U);
  EXPECT_EQ(module.getActualVolume(0), 5U);

  // t = 0 ms: loop records start time and startVolume = 5
  module.loop();
  EXPECT_EQ(module.getActualVolume(0), 5U);

  // t = 25 ms (25% of 80 change -> +20 -> 25)
  fakeTime.advanceTime(25);
  module.loop();
  EXPECT_EQ(module.getActualVolume(0), 25U);

  // t = 50 ms (50% of 80 change -> +40 -> 45)
  fakeTime.advanceTime(25);
  module.loop();
  EXPECT_EQ(module.getActualVolume(0), 45U);

  // t = 75 ms (75% of 80 change -> +60 -> 65)
  fakeTime.advanceTime(25);
  module.loop();
  EXPECT_EQ(module.getActualVolume(0), 65U);

  // t = 100 ms (reached duration -> targetVolume = 85)
  fakeTime.advanceTime(25);
  module.loop();
  EXPECT_EQ(module.getActualVolume(0), 85U);

  // Further time advance keeps it at 85
  fakeTime.advanceTime(50);
  module.loop();
  EXPECT_EQ(module.getActualVolume(0), 85U);
}

TEST_P(StandardAudioModuleControlTest, TargetVolumeChangedMidRamp_RestartsRampFromCurrentActualVolume) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.setup();

  // Start ramping sink 0 from 0 to 100
  module.setVolume(0, 0);
  module.loop();
  fakeTime.advanceTime(100);
  module.loop();
  ASSERT_EQ(module.getActualVolume(0), 0U);

  module.setVolume(100, 0);
  module.loop(); // t = 0 ms of ramp (actual = 0)

  fakeTime.advanceTime(50);
  module.loop(); // t = 50 ms -> halfway, actual is 50
  ASSERT_EQ(module.getActualVolume(0), 50U);

  // Change direction mid-ramp: target becomes 10 (total change -40 over a new 100 ms window starting from 50)
  module.setVolume(10, 0);
  module.loop(); // t = 0 ms of new ramp, actual stays 50
  EXPECT_EQ(module.getActualVolume(0), 50U);

  fakeTime.advanceTime(50);
  module.loop(); // t = 50 ms of new ramp -> halfway between 50 and 10 -> 30
  EXPECT_EQ(module.getActualVolume(0), 30U);

  fakeTime.advanceTime(50);
  module.loop(); // t = 100 ms of new ramp -> reached 10
  EXPECT_EQ(module.getActualVolume(0), 10U);
}

TEST_P(StandardAudioModuleControlTest, MultipleSinksVolumeChangeSimultaneously_RampsEachSinkIndependently) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.setup();

  // Initialize sink 0 to 10, sink 1 to 90, sink 2 to 50
  module.setVolume(10, 0);
  module.setVolume(90, 1);
  module.setVolume(50, 2);
  module.loop();
  fakeTime.advanceTime(100);
  module.loop();
  ASSERT_EQ(module.getActualVolume(0), 10U);
  ASSERT_EQ(module.getActualVolume(1), 90U);
  ASSERT_EQ(module.getActualVolume(2), 50U);

  // Sink 0 ramps up (10 -> 70), sink 1 ramps down (90 -> 10), sink 2 starts 50 ms later (50 -> 100)
  module.setVolume(70, 0);
  module.setVolume(10, 1);
  module.loop(); // t = 0

  fakeTime.advanceTime(50);
  module.setVolume(100, 2);
  module.loop(); // t = 50 for sink 0 & 1; t = 0 for sink 2
  EXPECT_EQ(module.getActualVolume(0), 40U);
  EXPECT_EQ(module.getActualVolume(1), 50U);
  EXPECT_EQ(module.getActualVolume(2), 50U);

  fakeTime.advanceTime(50);
  module.loop(); // t = 100 for sink 0 & 1 (finished); t = 50 for sink 2 (halfway: 75)
  EXPECT_EQ(module.getActualVolume(0), 70U);
  EXPECT_EQ(module.getActualVolume(1), 10U);
  EXPECT_EQ(module.getActualVolume(2), 75U);

  fakeTime.advanceTime(50);
  module.loop(); // t = 100 for sink 2 (finished: 100)
  EXPECT_EQ(module.getActualVolume(2), 100U);
}

TEST_P(StandardAudioModuleControlTest, VolumeBounds_ClampsNegativeAndAboveMaxAndIncreaseDecreaseAtLimits) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.setup();

  // Above max (100) -> clamped to 100, increaseVolume stays at 100
  module.setVolume(150, 0);
  EXPECT_EQ(module.getVolume(0), 100U);
  module.increaseVolume(0);
  EXPECT_EQ(module.getVolume(0), 100U);
  module.decreaseVolume(0);
  EXPECT_EQ(module.getVolume(0), 99U);

  // Below 0 (negative) -> clamped to 0, decreaseVolume stays at 0
  module.setVolume(-1, 0);
  EXPECT_EQ(module.getVolume(0), 0U);
  module.setVolume(-200, 0);
  EXPECT_EQ(module.getVolume(0), 0U);
  module.decreaseVolume(0);
  EXPECT_EQ(module.getVolume(0), 0U);
  module.increaseVolume(0);
  EXPECT_EQ(module.getVolume(0), 1U);

  // Out-of-range sink index (< 0 or >= 10) falls back to the last sink (9)
  module.setVolume(42, -1);
  EXPECT_EQ(module.getVolume(9), 42U);
  module.setVolume(77, 99);
  EXPECT_EQ(module.getVolume(9), 77U);
}

TEST_P(StandardAudioModuleControlTest, DecoderSelection_SelectsMatchingExtensionCaseInsensitivelyAndIgnoresUnsupported) {
  ::testing::NiceMock<MockAudioDecoder> wavDecoder;
  ON_CALL(wavDecoder, getSupportedExtension()).WillByDefault(::testing::Return(".wav"));
  ON_CALL(wavDecoder, getEstimatedByteRate()).WillByDefault(::testing::Return(176000));

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder); // .mp3
  module.addDecoder(wavDecoder);  // .wav
  module.setup();

  // Unsupported extension: ignored, nothing staged
  module.playFile("/sound.ogg", 2);
  EXPECT_STREQ(module.getNextPath(), "");
  EXPECT_EQ(module.getNextPlayingOnSink(), -1);

  // Case-insensitive match for .WAV
  module.playFile("/ALARM.WAV", 2);
  EXPECT_STREQ(module.getNextPath(), "/ALARM.WAV");
  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_EQ(module.getCurrentDecoder(), &wavDecoder);
  EXPECT_EQ(module.getPlayingOnSink(), 2);

  // Simulate running playback on sink 2; an unsupported format even on higher-priority sink 0 must not disturb it
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.playFile("/higher_prio.flac", 0);
  EXPECT_STREQ(module.getNextPath(), "");
  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getPlayState(), "RUNNING");
  EXPECT_EQ(module.getPlayingOnSink(), 2);
}

TEST_P(StandardAudioModuleControlTest, PlayNextInLoop_StopsActivePlaybackThenStartsNextAndCalculatesPrebufferSize) {
  constexpr uint32_t kMp3ByteRate = 32000;
  constexpr uint32_t kWavByteRate = 176000;

  ::testing::NiceMock<MockAudioDecoder> wavDecoder;
  ON_CALL(wavDecoder, getSupportedExtension()).WillByDefault(::testing::Return(".wav"));
  ON_CALL(wavDecoder, getEstimatedByteRate()).WillByDefault(::testing::Return(kWavByteRate));

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder); // .mp3, 32000 B/s
  module.addDecoder(wavDecoder);  // .wav, 176000 B/s
  module.setup();

  // 1) Start host playback on sink 3 -> check host prebuffer size calculation
  module.playHost("http://example.com/radio.mp3", 3);
  fakeTime.advanceTime(101);
  module.loop();

  size_t expectedHostPrebuffer = std::clamp(
      static_cast<size_t>((static_cast<uint64_t>(config.defaultHostPrebufferMs) * kMp3ByteRate) / 1000ULL),
      config.bufSize,
      config.ringBufSize);
  EXPECT_EQ(module.getPrebufferSize(), expectedHostPrebuffer);
  EXPECT_STREQ(module.getCurrentPath(), "http://example.com/radio.mp3");
  EXPECT_STREQ(module.getPlayState(), "REQUEST_START");
  EXPECT_STREQ(module.getDownloadState(), "REQUEST_START");

  // Simulate both tasks running and putting data into the ring buffer
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);
  std::vector<uint8_t> dummyData(1024, 0xAA);
  module.ringBuffer().write(dummyData.data(), dummyData.size(), 100);
  ASSERT_EQ(module.getBufferUsed(), 1024);

  // 2) Queue higher-priority file playback on sink 1
  module.playFile("/alert.wav", 1);
  EXPECT_STREQ(module.getNextPath(), "/alert.wav");

  // First loop after interval: tasks are not STOPPED yet -> calls stop() (REQUEST_STOP), keeps nextPath queued
  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getPlayState(), "REQUEST_STOP");
  EXPECT_STREQ(module.getDownloadState(), "REQUEST_STOP");
  EXPECT_STREQ(module.getNextPath(), "/alert.wav");
  EXPECT_STREQ(module.getCurrentPath(), "http://example.com/radio.mp3");

  // Simulate tasks finishing shutdown
  module.setPlayState(AudioTaskState::STOPPING);
  module.setPlayState(AudioTaskState::STOPPED);
  module.setDownloadState(DownloadTaskState::STOPPED);

  // Next loop after interval: both tasks are STOPPED -> playNext() drains ring buffer, switches to /alert.wav, calculates file prebuffer
  fakeTime.advanceTime(101);
  module.loop();

  size_t expectedFilePrebuffer = std::clamp(
      static_cast<size_t>((static_cast<uint64_t>(config.defaultFilePrebufferMs) * kWavByteRate) / 1000ULL),
      config.bufSize,
      config.ringBufSize);
  EXPECT_EQ(module.getPrebufferSize(), expectedFilePrebuffer);
  EXPECT_STREQ(module.getCurrentPath(), "/alert.wav");
  EXPECT_STREQ(module.getNextPath(), "");
  EXPECT_EQ(module.getPlayingOnSink(), 1);
  EXPECT_EQ(module.getBufferUsed(), 0); // drained by playNext()
  EXPECT_STREQ(module.getPlayState(), "REQUEST_START");
  EXPECT_STREQ(module.getDownloadState(), "REQUEST_START");
}

TEST_P(StandardAudioModuleControlTest, PlayWithHigherPriorityThanCurrent_StopsCurrentAndStartsNew) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  // Start playing on sink 5
  module.playFile("/low.mp3", 5);
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  // Higher priority (sink 2 < sink 5) arrives
  module.playFile("/high.mp3", 2);
  EXPECT_STREQ(module.getNextPath(), "/high.mp3");
  EXPECT_EQ(module.getNextPlayingOnSink(), 2);

  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getPlayState(), "REQUEST_STOP");
  EXPECT_STREQ(module.getDownloadState(), "REQUEST_STOP");

  module.setPlayState(AudioTaskState::STOPPING);
  module.setPlayState(AudioTaskState::STOPPED);
  module.setDownloadState(DownloadTaskState::STOPPED);

  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getCurrentPath(), "/high.mp3");
  EXPECT_EQ(module.getPlayingOnSink(), 2);
  EXPECT_STREQ(module.getPlayState(), "REQUEST_START");
}

TEST_P(StandardAudioModuleControlTest, PlayWithLowerOrEqualPriorityThanCurrent_DoesNotStopCurrent) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  // Start playing on sink 3
  module.playFile("/current.mp3", 3);
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  // Equal priority (sink 3) and lower priority (sink 4, sink 9) are all ignored
  module.playFile("/equal.mp3", 3);
  EXPECT_STREQ(module.getNextPath(), "");
  EXPECT_EQ(module.getNextPlayingOnSink(), -1);

  module.playFile("/lower.mp3", 4);
  EXPECT_STREQ(module.getNextPath(), "");
  EXPECT_EQ(module.getNextPlayingOnSink(), -1);

  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getPlayState(), "RUNNING");
  EXPECT_STREQ(module.getCurrentPath(), "/current.mp3");
  EXPECT_EQ(module.getPlayingOnSink(), 3);
}

TEST_P(StandardAudioModuleControlTest, QueuedNextPlay_ReplacedByHigherPriorityBeforeLoopRuns) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  // Queue on sink 4, then before loop() runs, queue higher priority on sink 1
  module.playFile("/first_queued.mp3", 4);
  EXPECT_STREQ(module.getNextPath(), "/first_queued.mp3");
  EXPECT_EQ(module.getNextPlayingOnSink(), 4);

  module.playFile("/higher_queued.mp3", 1);
  EXPECT_STREQ(module.getNextPath(), "/higher_queued.mp3");
  EXPECT_EQ(module.getNextPlayingOnSink(), 1);

  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getCurrentPath(), "/higher_queued.mp3");
  EXPECT_EQ(module.getPlayingOnSink(), 1);
}

TEST_P(StandardAudioModuleControlTest, QueuedNextPlay_KeptWhenLowerOrEqualPriorityArrivesBeforeLoopRuns) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  // Queue on sink 2, then before loop() runs, try equal (2) and lower (5) priority
  module.playFile("/kept_queued.mp3", 2);
  module.playFile("/equal_ignored.mp3", 2);
  module.playFile("/lower_ignored.mp3", 5);

  EXPECT_STREQ(module.getNextPath(), "/kept_queued.mp3");
  EXPECT_EQ(module.getNextPlayingOnSink(), 2);

  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getCurrentPath(), "/kept_queued.mp3");
  EXPECT_EQ(module.getPlayingOnSink(), 2);
}

TEST_P(StandardAudioModuleControlTest, PauseAndResume_KeepsRingBufferContentAndRestartsSameTrack) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  module.playFile("/podcast.mp3", 2);
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  std::vector<uint8_t> bufferedAudio(2048, 0x5A);
  module.ringBuffer().write(bufferedAudio.data(), bufferedAudio.size(), 100);
  ASSERT_EQ(module.getBufferUsed(), 2048);

  module.pause();
  EXPECT_TRUE(module.isPaused());
  EXPECT_STREQ(module.getPlayState(), "REQUEST_STOP");
  EXPECT_STREQ(module.getDownloadState(), "REQUEST_STOP");

  // Tasks finish stopping
  module.setPlayState(AudioTaskState::STOPPING);
  module.setPlayState(AudioTaskState::STOPPED);
  module.setDownloadState(DownloadTaskState::STOPPED);

  module.resume();
  EXPECT_FALSE(module.isPaused());
  EXPECT_STREQ(module.getNextPath(), "/podcast.mp3");

  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getCurrentPath(), "/podcast.mp3");
  EXPECT_EQ(module.getPlayingOnSink(), 2);
  EXPECT_STREQ(module.getPlayState(), "REQUEST_START");
  EXPECT_STREQ(module.getDownloadState(), "REQUEST_START");
  // Ring buffer must NOT be drained on resume
  EXPECT_EQ(module.getBufferUsed(), 2048);
}

TEST_P(StandardAudioModuleControlTest, PauseWhenNotRunning_HasNoEffect) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  // In STOPPED state
  module.pause();
  EXPECT_FALSE(module.isPaused());
  EXPECT_STREQ(module.getPlayState(), "STOPPED");

  // In REQUEST_START / STARTING / PREBUFFER / WAITING states
  module.playFile("/song.mp3", 0);
  fakeTime.advanceTime(101);
  module.loop();
  ASSERT_STREQ(module.getPlayState(), "REQUEST_START");
  module.pause();
  EXPECT_FALSE(module.isPaused());
  EXPECT_STREQ(module.getPlayState(), "REQUEST_START");

  module.setPlayState(AudioTaskState::STARTING);
  module.pause();
  EXPECT_FALSE(module.isPaused());
  EXPECT_STREQ(module.getPlayState(), "STARTING");

  module.setPlayState(AudioTaskState::PREBUFFER);
  module.pause();
  EXPECT_FALSE(module.isPaused());
  EXPECT_STREQ(module.getPlayState(), "PREBUFFER");
}

TEST_P(StandardAudioModuleControlTest, ResumeWhenNotStopped_HasNoEffect) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  module.playFile("/song.mp3", 0);
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  module.pause();
  ASSERT_TRUE(module.isPaused());

  // Still REQUEST_STOP / STOPPING -> resume() must do nothing and stay paused
  module.resume();
  EXPECT_TRUE(module.isPaused());
  EXPECT_STREQ(module.getNextPath(), "");

  // Play task stopped, but download task still running -> resume() still does nothing
  module.setPlayState(AudioTaskState::STOPPING);
  module.setPlayState(AudioTaskState::STOPPED);
  module.resume();
  EXPECT_TRUE(module.isPaused());
  EXPECT_STREQ(module.getNextPath(), "");

  // Once download task is also STOPPED, resume() succeeds
  module.setDownloadState(DownloadTaskState::STOPPED);
  module.resume();
  EXPECT_FALSE(module.isPaused());
  EXPECT_STREQ(module.getNextPath(), "/song.mp3");
}

TEST_P(StandardAudioModuleControlTest, Combination_PlayPauseStop_ClearsPauseSoResumeDoesNotRestart) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  module.playFile("/song.mp3", 0);
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  module.pause();
  ASSERT_TRUE(module.isPaused());

  module.stop();
  EXPECT_FALSE(module.isPaused());

  module.setPlayState(AudioTaskState::STOPPING);
  module.setPlayState(AudioTaskState::STOPPED);
  module.setDownloadState(DownloadTaskState::STOPPED);

  module.resume();
  EXPECT_STREQ(module.getNextPath(), "");
  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
}

TEST_P(StandardAudioModuleControlTest, Combination_PlayPausePlay_AllowsLowerPriorityOnceStoppedAndDrainsBuffer) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  // Play on high-priority sink 1
  module.playFile("/first.mp3", 1);
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  std::vector<uint8_t> leftover(1024, 0x77);
  module.ringBuffer().write(leftover.data(), leftover.size(), 100);

  // Pause and let tasks reach STOPPED
  module.pause();
  module.setPlayState(AudioTaskState::STOPPING);
  module.setPlayState(AudioTaskState::STOPPED);
  module.setDownloadState(DownloadTaskState::STOPPED);
  ASSERT_TRUE(module.isPaused());

  // Play new file on lower-priority sink 5 -> accepted because _playState is STOPPED, clears _paused and drains buffer
  module.playFile("/second.mp3", 5);
  EXPECT_FALSE(module.isPaused());
  EXPECT_STREQ(module.getNextPath(), "/second.mp3");

  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getCurrentPath(), "/second.mp3");
  EXPECT_EQ(module.getPlayingOnSink(), 5);
  EXPECT_EQ(module.getBufferUsed(), 0);
  EXPECT_STREQ(module.getPlayState(), "REQUEST_START");
}

TEST_P(StandardAudioModuleControlTest, Combination_PlayPausePauseResume_SecondPauseIsNoOpAndResumeWorks) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  module.playFile("/song.mp3", 2);
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  module.pause();
  EXPECT_TRUE(module.isPaused());
  // Second pause while already pausing/paused
  module.pause();
  EXPECT_TRUE(module.isPaused());

  module.setPlayState(AudioTaskState::STOPPING);
  module.setPlayState(AudioTaskState::STOPPED);
  module.setDownloadState(DownloadTaskState::STOPPED);

  // Another pause while STOPPED and paused must not clear _paused
  module.pause();
  EXPECT_TRUE(module.isPaused());

  module.resume();
  EXPECT_FALSE(module.isPaused());
  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getCurrentPath(), "/song.mp3");
  EXPECT_STREQ(module.getPlayState(), "REQUEST_START");
}

TEST_P(StandardAudioModuleControlTest, Combination_PlayPauseResumeResume_SecondResumeIsNoOp) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  module.playFile("/song.mp3", 2);
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  module.pause();
  module.setPlayState(AudioTaskState::STOPPING);
  module.setPlayState(AudioTaskState::STOPPED);
  module.setDownloadState(DownloadTaskState::STOPPED);

  module.resume();
  EXPECT_FALSE(module.isPaused());
  EXPECT_STREQ(module.getNextPath(), "/song.mp3");

  // Second resume before loop() runs (already not paused) and after loop() runs (REQUEST_START)
  module.resume();
  EXPECT_STREQ(module.getNextPath(), "/song.mp3");

  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getPlayState(), "REQUEST_START");
  EXPECT_STREQ(module.getNextPath(), "");

  module.resume();
  EXPECT_STREQ(module.getNextPath(), "");
}

TEST_P(StandardAudioModuleControlTest, Combination_PlayPauseResumeStop_StopsResumedPlayback) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  module.playFile("/song.mp3", 2);
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  module.pause();
  module.setPlayState(AudioTaskState::STOPPING);
  module.setPlayState(AudioTaskState::STOPPED);
  module.setDownloadState(DownloadTaskState::STOPPED);

  module.resume();
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  module.stop();
  EXPECT_FALSE(module.isPaused());
  EXPECT_STREQ(module.getPlayState(), "REQUEST_STOP");
  EXPECT_STREQ(module.getDownloadState(), "REQUEST_STOP");
}

TEST_P(StandardAudioModuleControlTest, Combination_PlayStopPlay_StartsSecondTrackAfterFirstStops) {
  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  module.playFile("/first.mp3", 1);
  fakeTime.advanceTime(101);
  module.loop();
  module.setPlayState(AudioTaskState::STARTING);
  module.setPlayState(AudioTaskState::RUNNING);
  module.setDownloadState(DownloadTaskState::STARTING);
  module.setDownloadState(DownloadTaskState::RUNNING);

  module.stop();
  EXPECT_STREQ(module.getPlayState(), "REQUEST_STOP");
  EXPECT_STREQ(module.getDownloadState(), "REQUEST_STOP");

  module.setPlayState(AudioTaskState::STOPPING);
  module.setPlayState(AudioTaskState::STOPPED);
  module.setDownloadState(DownloadTaskState::STOPPED);

  // Even a lower-priority sink (4 > 1) can start now because _playState is STOPPED
  module.playFile("/second.mp3", 4);
  fakeTime.advanceTime(101);
  module.loop();
  EXPECT_STREQ(module.getCurrentPath(), "/second.mp3");
  EXPECT_EQ(module.getPlayingOnSink(), 4);
  EXPECT_STREQ(module.getPlayState(), "REQUEST_START");
  EXPECT_STREQ(module.getDownloadState(), "REQUEST_START");
}

INSTANTIATE_TEST_SUITE_P(
    AudioConfigs,
    StandardAudioModuleControlTest,
    ::testing::Values(kNoPsramParam, kWithPsramParam),
    audioConfigParamName);
