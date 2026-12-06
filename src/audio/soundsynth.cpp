#include "audio/soundsynth.h"

#include <QtEndian>

#include <algorithm>
#include <cmath>

namespace sound {

const char *name(Sound s)
{
    switch (s) {
    case Sound::Move:    return "move";
    case Sound::Capture: return "capture";
    case Sound::Check:   return "check";
    case Sound::Castle:  return "castle";
    case Sound::Promote: return "promote";
    case Sound::GameWin:  return "game-win";
    case Sound::GameLoss: return "game-loss";
    case Sound::GameDraw: return "game-draw";
    case Sound::LowTime: return "low-time";
    }
    return "";
}

namespace {

constexpr double Pi = 3.14159265358979323846;

struct Buffer {
    std::vector<double> s;
    explicit Buffer(double seconds) : s(size_t(seconds * SampleRate), 0.0) {}
};

// Fixed-seed noise: the same sounds on every run and every machine.
struct Noise {
    uint32_t state = 0x9e3779b9u;
    double next()
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state / 2147483647.5 - 1.0;
    }
};

struct Knock {
    double at = 0;          // seconds from the start of the sound
    double pitch = 600;     // lowest resonance of the "bar", Hz
    double decay = 0.030;   // seconds for the lowest resonance to fall to 1/e
    double gain = 1.0;
    double brightness = 1;  // more = louder upper resonances and a sharper click
    double body = 0.5;      // low thump of the board underneath
};

// One wooden hit. A free wooden bar rings at about 1 : 2.76 : 5.40 : 8.93 of its
// lowest frequency, and wood damps the high ones much faster: that is what makes
// it sound like a "tok" rather than a bell or a beep.
void addKnock(Buffer &b, const Knock &k, Noise &noise)
{
    static const double ratios[] = {1.0, 2.76, 5.40, 8.93};
    static const double amps[] = {1.0, 0.55, 0.28, 0.14};
    const size_t start = size_t(k.at * SampleRate);
    const size_t length = size_t(std::min(0.45, k.decay * 7) * SampleRate);
    // The click is band-limited (about 1-4 kHz): unfiltered noise reaches 20 kHz
    // and sounds like a hiss or a digital tick, not like wood.
    double hp = 0, prev = 0, lp = 0;
    for (size_t i = 0; i < length && start + i < b.s.size(); ++i) {
        const double t = double(i) / SampleRate;
        double v = 0;
        for (int m = 0; m < 4; ++m) {
            const double f = k.pitch * ratios[m];
            if (f > SampleRate * 0.45)
                break;
            const double tau = k.decay / std::pow(ratios[m], 0.9);
            const double a = amps[m] * (m == 0 ? 1.0 : std::pow(k.brightness, 0.7));
            v += a * std::sin(2 * Pi * f * t) * std::exp(-t / tau);
        }
        // Low body thump, gently pitched down as it fades.
        const double bodyF = 150 * (1 + 0.3 * std::exp(-t / 0.01));
        v += k.body * 0.8 * std::sin(2 * Pi * bodyF * t) * std::exp(-t / 0.018);
        // The click of the hit: about 1.5 ms of high-passed noise.
        if (t < 0.004) {
            const double n = noise.next();
            hp = 0.85 * (hp + n - prev);  // high-pass, ~1 kHz
            prev = n;
            lp += 0.45 * (hp - lp);       // low-pass, ~4 kHz
            v += 0.7 * k.brightness * lp * std::exp(-t / 0.0015);
        }
        // 0.3 ms fade-in: no digital click at the very first sample.
        v *= std::min(1.0, t / 0.0003);
        b.s[start + i] += k.gain * v;
    }
}

std::vector<int16_t> finish(Buffer &b, double peak)
{
    double max = 1e-9;
    for (double v : b.s)
        max = std::max(max, std::abs(v));
    // Short fade-out, so nothing is cut off with a click.
    const size_t fade = std::min<size_t>(b.s.size(), SampleRate / 200);
    for (size_t i = 0; i < fade; ++i)
        b.s[b.s.size() - 1 - i] *= double(i) / fade;
    std::vector<int16_t> out(b.s.size());
    for (size_t i = 0; i < b.s.size(); ++i)
        out[i] = int16_t(std::lround(b.s[i] / max * peak * 32767));
    return out;
}

} // namespace

std::vector<int16_t> synthesize(Sound s)
{
    Noise noise;
    switch (s) {
    case Sound::Move: {  // a piece set down on the board
        Buffer b(0.16);
        addKnock(b, {0, 620, 0.026, 1.0, 1.0, 0.55}, noise);
        return finish(b, 0.32);
    }
    case Sound::Capture: {  // sharper and louder, with the taken piece knocked over just after
        Buffer b(0.22);
        addKnock(b, {0, 700, 0.022, 1.0, 1.6, 0.7}, noise);
        addKnock(b, {0.028, 930, 0.016, 0.45, 1.3, 0.2}, noise);
        return finish(b, 0.40);
    }
    case Sound::Check: {  // a quick, higher double knock
        Buffer b(0.24);
        addKnock(b, {0, 880, 0.020, 1.0, 1.4, 0.35}, noise);
        addKnock(b, {0.085, 880, 0.020, 0.85, 1.4, 0.3}, noise);
        return finish(b, 0.36);
    }
    case Sound::Castle: {  // king, then rook a little lower
        Buffer b(0.28);
        addKnock(b, {0, 620, 0.026, 1.0, 1.0, 0.55}, noise);
        addKnock(b, {0.115, 540, 0.026, 0.9, 1.0, 0.55}, noise);
        return finish(b, 0.32);
    }
    case Sound::Promote: {  // the pawn set down, then three light rising taps
        Buffer b(0.36);
        addKnock(b, {0, 620, 0.026, 1.0, 1.0, 0.55}, noise);
        addKnock(b, {0.10, 990, 0.030, 0.45, 0.7, 0.0}, noise);
        addKnock(b, {0.16, 1180, 0.030, 0.45, 0.7, 0.0}, noise);
        addKnock(b, {0.22, 1480, 0.040, 0.50, 0.7, 0.0}, noise);
        return finish(b, 0.32);
    }
    case Sound::GameWin:
    case Sound::GameLoss:
    case Sound::GameDraw: {  // three deep woodblock knocks, falling
        Buffer b(0.75);
        addKnock(b, {0, 420, 0.060, 1.0, 0.8, 0.8}, noise);
        addKnock(b, {0.17, 370, 0.060, 0.9, 0.8, 0.8}, noise);
        addKnock(b, {0.34, 310, 0.080, 1.0, 0.8, 0.9}, noise);
        return finish(b, 0.36);
    }
    case Sound::LowTime: {  // a soft clock tick-tock
        Buffer b(0.26);
        addKnock(b, {0, 1500, 0.012, 1.0, 1.2, 0.0}, noise);
        addKnock(b, {0.13, 1250, 0.012, 0.85, 1.2, 0.0}, noise);
        return finish(b, 0.26);
    }
    }
    return {};
}

QByteArray wavFile(const std::vector<int16_t> &samples, int sampleRate)
{
    QByteArray out;
    auto u32 = [&](quint32 v) { v = qToLittleEndian(v); out.append(reinterpret_cast<const char *>(&v), 4); };
    auto u16 = [&](quint16 v) { v = qToLittleEndian(v); out.append(reinterpret_cast<const char *>(&v), 2); };
    const quint32 dataBytes = quint32(samples.size() * 2);
    out.append("RIFF");
    u32(36 + dataBytes);
    out.append("WAVEfmt ");
    u32(16);              // fmt chunk size
    u16(1);               // PCM
    u16(1);               // mono
    u32(quint32(sampleRate));
    u32(quint32(sampleRate * 2));  // bytes per second
    u16(2);               // bytes per frame
    u16(16);              // bits per sample
    out.append("data");
    u32(dataBytes);
    for (int16_t s : samples)
        u16(quint16(s));
    return out;
}

} // namespace sound
