// The built-in sounds, made by code: short wooden knocks, not beeps.
// Each knock is a tiny noise click (the hit) that rings a few strongly damped
// resonances in the ratios of a wooden bar, over a soft low "body" thump.
// No sound files are downloaded or shipped; the samples are computed at startup.
#pragma once

#include <QByteArray>

#include <cstdint>
#include <vector>

namespace sound {

// The game end has three sounds, seen from the player's side: won, lost, drawn.
enum class Sound { Move, Capture, Check, Castle, Promote, GameWin, GameLoss, GameDraw, LowTime };
constexpr Sound AllSounds[] = {Sound::Move,    Sound::Capture, Sound::Check,    Sound::Castle,  Sound::Promote,
                               Sound::GameWin, Sound::GameLoss, Sound::GameDraw, Sound::LowTime};

// File name stem: "move", "capture", "check", "castle", "promote", "game-win",
// "game-loss", "game-draw", "low-time".
const char *name(Sound s);

constexpr int SampleRate = 44100;

// Mono 16-bit samples, peak well below full scale (the sounds are meant to be quiet).
std::vector<int16_t> synthesize(Sound s);

// A complete .wav file (RIFF, PCM 16-bit mono) for the samples.
QByteArray wavFile(const std::vector<int16_t> &samples, int sampleRate = SampleRate);

} // namespace sound
