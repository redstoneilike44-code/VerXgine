// The built-in sounds, made by code: short wooden knocks, not beeps.
// Each knock is a tiny noise click (the hit) that rings a few strongly damped
// resonances in the ratios of a wooden bar, over a soft low "body" thump.
// No sound files are downloaded or shipped; the samples are computed at startup.
#pragma once

#include <QByteArray>

#include <cstdint>
#include <vector>

namespace sound {

enum class Sound { Move, Capture, Check, Castle, Promote, GameEnd, LowTime };
constexpr Sound AllSounds[] = {Sound::Move,    Sound::Capture, Sound::Check,  Sound::Castle,
                               Sound::Promote, Sound::GameEnd, Sound::LowTime};

// File name stem: "move", "capture", "check", "castle", "promote", "game-end", "low-time".
const char *name(Sound s);

constexpr int SampleRate = 44100;

// Mono 16-bit samples, peak well below full scale (the sounds are meant to be quiet).
std::vector<int16_t> synthesize(Sound s);

// A complete .wav file (RIFF, PCM 16-bit mono) for the samples.
QByteArray wavFile(const std::vector<int16_t> &samples, int sampleRate = SampleRate);

} // namespace sound
