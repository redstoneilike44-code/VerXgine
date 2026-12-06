// Plays the game sounds. For each sound, the first that exists:
//   1. the user's own file in userDirectory() ("move.wav", "capture.ogg", ...),
//   2. a bundled recording (resources/sounds: PyChess's move and capture, GPL-3+),
//   3. the code-made fallback from soundsynth, written once to the cache folder.
#pragma once

#include "audio/soundsynth.h"
#include "chess/game.h"

#include <QHash>
#include <QObject>
#include <QString>

class QAudioOutput;
class QMediaPlayer;
class QSoundEffect;

class SoundPlayer : public QObject {
    Q_OBJECT
public:
    // `silent`: never touch the audio device, only remember what would play (tests).
    explicit SoundPlayer(bool silent, QObject *parent = nullptr);

    bool isEnabled() const { return enabled_; }
    void setEnabled(bool on);
    int volume() const { return volume_; }  // 0..100
    void setVolume(int percent);

    void play(sound::Sound s);
    // The sound for the move that led to `ply` (1 = first move): check, promotion,
    // castling, capture or move. The game end has its own sound, played on its own.
    static sound::Sound soundFor(const chess::Game &game, int ply);
    // The game-end sound from the point of view of `viewer` (the human in You vs
    // Engine); `viewer` empty = no side (two engines, or two humans): a decisive
    // result is then a win.
    static sound::Sound endSoundFor(chess::Result result, std::optional<chess::Color> viewer);

    // ~/.config/verxgine/sounds: own files here replace the built-in sounds.
    static QString userDirectory();
    // Writes the built-in sounds (bundled and code-made) as .wav files into `dir`,
    // e.g. as a start for own ones.
    static bool exportBuiltIn(const QString &dir, QString *error = nullptr);
    // Looks for own files again (after the user changed the folder).
    void reload();
    // The file used for a sound: an own file, a bundled one (":/resources/sounds/..."), or the generated one.
    QString fileFor(sound::Sound s) const { return files_.value(int(s)); }
    bool isCustom(sound::Sound s) const;
    bool isBundled(sound::Sound s) const { return fileFor(s).startsWith(":/"); }
    // Where a sound comes from, for the Own sounds dialog: "own: move.ogg", "PyChess", "made by code".
    QString origin(sound::Sound s) const;

    // For tests: what was played last, and how often anything was played.
    std::optional<sound::Sound> lastPlayed() const { return lastPlayed_; }
    int playCount() const { return playCount_; }

private:
    void applyVolume();

    bool silent_;
    bool enabled_ = true;
    int volume_ = 60;
    QHash<int, QString> files_;
    QHash<int, QSoundEffect *> effects_;  // .wav: low latency
    QHash<int, QMediaPlayer *> players_;  // other formats (.ogg, .mp3, .flac)
    QAudioOutput *output_ = nullptr;
    std::optional<sound::Sound> lastPlayed_;
    int playCount_ = 0;
};
