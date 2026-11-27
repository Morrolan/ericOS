#include "system_sounds.h"
#include "audio_engine.h"
#include "settings.h"

namespace EricSounds {
namespace {
constexpr uint32_t SampleRate = 22050;
// Starting and stopping the output each pops the speaker, so it stays open for a
// while after a sound: typing then gives one clean tick per key.
constexpr uint32_t HoldOpenMs = 20000;

struct Tone {
  uint16_t hz;
  uint32_t us;   // length in microseconds
  int16_t amplitude;
};

// The start-up chirp: a rising three-note beep, like an old terminal's self-test.
constexpr Tone BootTones[] = {{660, 70000, 6000}, {0, 30000, 0}, {880, 70000, 6000}, {0, 30000, 0}, {1320, 140000, 6000}};
// A key click: one cycle of a square wave, under a millisecond, so it is a single
// tick rather than a tone.
constexpr Tone ClickTones[] = {{1500, 700, 7000}};

const Tone *tones = nullptr;
uint8_t toneCount = 0;
uint8_t toneIndex = 0;
uint32_t sampleInTone = 0;
uint32_t phase = 0;
bool outputOpen = false;   // the synth output was started here
uint32_t closeAt = 0;

bool audioFree() {
  return EricAudioEngine::isOwner(EricAudioEngine::Owner::None) && !EricAudioEngine::outputRunning() &&
         (outputOpen || !EricAudioEngine::synthOutputRunning());
}

void start(const Tone *list, uint8_t count) {
  if (EricSettings::current().volume == 0 || !audioFree()) return;
  EricAudioEngine::prepareSynthOutput();
  AudioOutputPWM &out = EricAudioEngine::synthOutput();
  if (!outputOpen) {
    out.setFrequency(SampleRate);
    if (!out.begin()) return;
    outputOpen = true;
  }
  tones = list;
  toneCount = count;
  toneIndex = 0;
  sampleInTone = 0;
  phase = 0;
}

// The next sample of the queued tones; false when they are done.
bool nextSample(int16_t &value) {
  while (toneIndex < toneCount) {
    const Tone &tone = tones[toneIndex];
    const uint32_t length = static_cast<uint32_t>((static_cast<uint64_t>(SampleRate) * tone.us) / 1000000ULL);
    if (sampleInTone >= length) { ++toneIndex; sampleInTone = 0; continue; }
    value = 0;
    if (tone.hz) {
      const uint32_t period = SampleRate / tone.hz;
      // Fade over the tone so it ends without a pop.
      const int32_t level = static_cast<int32_t>(tone.amplitude) * static_cast<int32_t>(length - sampleInTone) / static_cast<int32_t>(length);
      value = static_cast<int16_t>((phase % period) < period / 2 ? level : -level);
      ++phase;
    }
    ++sampleInTone;
    return true;
  }
  return false;
}
}

void boot() {
  if (EricSettings::current().bootSound) start(BootTones, sizeof(BootTones) / sizeof(BootTones[0]));
}

void click() {
  if (EricSettings::current().keyClick) start(ClickTones, sizeof(ClickTones) / sizeof(ClickTones[0]));
}

void stop() {
  toneCount = toneIndex = 0;
  if (outputOpen) {
    outputOpen = false;
    // Only end the output if it is still ours: T.R.A.C.K.S. reuses it.
    if (EricAudioEngine::isOwner(EricAudioEngine::Owner::None)) EricAudioEngine::synthOutput().end();
  }
}

void service() {
  if (!outputOpen) return;
  if (!EricAudioEngine::isOwner(EricAudioEngine::Owner::None) || EricAudioEngine::outputRunning()) {
    stop();
    return;
  }
  AudioOutputPWM &out = EricAudioEngine::synthOutput();
  if (toneIndex < toneCount) {
    static int16_t frames[64 * 2];
    while (out.availableForWrite() >= static_cast<int>(sizeof(frames))) {
      uint8_t count = 0;
      int16_t value = 0;
      while (count < 64 && nextSample(value)) {
        frames[count * 2] = value;
        frames[count * 2 + 1] = value;
        ++count;
      }
      if (!count) break;
      // The output only sends whole 64-frame blocks to the speaker; a part-filled
      // one waits for more sound. Pad the end with silence so a short click plays
      // now instead of waiting for the next few clicks.
      const bool last = count < 64;
      while (count < 64) { frames[count * 2] = frames[count * 2 + 1] = 0; ++count; }
      out.write(reinterpret_cast<uint8_t *>(frames), sizeof(frames));
      if (last) break;
    }
    closeAt = millis() + HoldOpenMs;
    return;
  }
  if (static_cast<int32_t>(millis() - closeAt) >= 0) stop();
}
}
