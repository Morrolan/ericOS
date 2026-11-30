#include "audio_engine.h"
#include "eric_config.h"
#include "settings.h"
#include "system_sounds.h"

namespace EricAudioEngine {
namespace {
AudioGeneratorMP3 sharedDecoder;
AudioOutputPWM sharedOutput;
AudioOutputPWM sharedSynthOutput;
Owner holder = Owner::None;
bool outputConfigured = false;
bool synthOutputConfigured = false;
}

AudioGeneratorMP3 &decoder() { return sharedDecoder; }
AudioOutputPWM &output() { return sharedOutput; }
AudioOutputPWM &synthOutput() { return sharedSynthOutput; }

bool prepareSynthOutput() {
  if (!synthOutputConfigured) {
    sharedSynthOutput.SetPinout(EricConfig::AudioLeft, EricConfig::AudioRight);
    sharedSynthOutput.SetGain(EricSettings::volumeGain());
    
    sharedSynthOutput.setBuffers(8, 64);
    synthOutputConfigured = true;
  }
  return true;
}

bool prepareOutput() {
  
  
  
  
  
  
  
  
  
  
  
  
  
  
  
  
  
  
  
  
  
  if (!outputConfigured) {
    sharedOutput.SetPinout(EricConfig::AudioLeft, EricConfig::AudioRight);
    sharedOutput.SetGain(EricSettings::volumeGain());
    outputConfigured = true;
  }
  return true;
}

bool outputRunning() { return sharedOutput.isRunning(); }
bool synthOutputRunning() { return sharedSynthOutput.isRunning(); }

void acquire(Owner who) {
  EricSounds::stop();   // a click or chirp gives the output up straight away
  if (sharedDecoder.isRunning()) sharedDecoder.stop();
  holder = who;
}

void release(Owner who) {
  if (holder != who) return;
  if (sharedDecoder.isRunning()) sharedDecoder.stop();
  holder = Owner::None;
}

bool isOwner(Owner who) { return holder == who; }
}
