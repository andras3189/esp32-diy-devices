#include <gmock/gmock.h>
#include <gtest/gtest.h>

// The only main() of the test_audio_standard suite: every .cpp file in this folder is linked into one test binary.
int main(int argc, char** argv) {
  ::testing::InitGoogleMock(&argc, argv);
  return RUN_ALL_TESTS();
}
