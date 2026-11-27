#pragma once

#include <Arduino.h>

// Short system sounds made on the synth output: a start-up chirp and key clicks.
// Each is switched on or off in the settings. They only play while nothing else
// (S.O.U.N.D., R.A.D.I.O., T.R.A.C.K.S.) has the audio, and give way at once when
// something takes it.
namespace EricSounds {
// Queue the start-up chirp, if it is switched on.
void boot();
// Queue a key click, if clicks are switched on.
void click();
// Feed queued sound to the output; call often (every loop pass).
void service();
// Silence and release the output now.
void stop();
}
