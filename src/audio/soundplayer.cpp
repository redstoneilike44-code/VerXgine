#include "audio/soundplayer.h"

#include <QAudioOutput>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMediaPlayer>
#include <QSaveFile>
#include <QSettings>
#include <QSoundEffect>
#include <QStandardPaths>
#include <QUrl>

using namespace chess;
using sound::Sound;

namespace {

// Bump when the synthesis changes, so old cached files are not reused.
constexpr int SynthVersion = 1;
const QStringList OwnFormats = {"wav", "ogg", "mp3", "flac", "opus"};

QString cacheDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)
           + QStringLiteral("/verxgine/sounds-v%1").arg(SynthVersion);
}

// Recordings shipped in the resources (see resources/sounds/LICENSE.md).
QString bundled(Sound s)
{
    // Promotion and low time have no recording of their own: they use the move click.
    const Sound file = s == Sound::Promote || s == Sound::LowTime ? Sound::Move : s;
    const QString path = QStringLiteral(":/resources/sounds/%1.wav").arg(sound::name(file));
    return QFileInfo::exists(path) ? path : QString();
}

bool writeWav(const QString &path, Sound s, QString *error)
{
    if (const QString b = bundled(s); !b.isEmpty()) {
        QFile::remove(path);
        if (QFile::copy(b, path)) {
            QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
            return true;
        }
        if (error)
            *error = "cannot write " + path;
        return false;
    }
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(sound::wavFile(sound::synthesize(s))) < 0 || !f.commit()) {
        if (error)
            *error = f.errorString();
        return false;
    }
    return true;
}

} // namespace

SoundPlayer::SoundPlayer(bool silent, QObject *parent) : QObject(parent), silent_(silent)
{
    QSettings st;
    enabled_ = st.value("sound/enabled", true).toBool();
    volume_ = std::clamp(st.value("sound/volume", 60).toInt(), 0, 100);
    reload();
}

QString SoundPlayer::userDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/verxgine/sounds";
}

bool SoundPlayer::exportBuiltIn(const QString &dir, QString *error)
{
    if (!QDir().mkpath(dir)) {
        if (error)
            *error = "cannot create " + dir;
        return false;
    }
    for (Sound s : sound::AllSounds)
        if (!writeWav(dir + '/' + sound::name(s) + ".wav", s, error))
            return false;
    return true;
}

bool SoundPlayer::isCustom(Sound s) const
{
    return fileFor(s).startsWith(userDirectory() + '/');
}

QString SoundPlayer::origin(Sound s) const
{
    if (isCustom(s))
        return "own: " + QFileInfo(fileFor(s)).fileName();
    return isBundled(s) ? QStringLiteral("PyChess (GPL-3.0-or-later)") : QStringLiteral("made by code");
}

void SoundPlayer::reload()
{
    qDeleteAll(effects_);
    qDeleteAll(players_);
    effects_.clear();
    players_.clear();
    files_.clear();

    const QString cache = cacheDirectory();
    QDir().mkpath(cache);
    for (Sound s : sound::AllSounds) {
        QString file;
        for (const QString &ext : OwnFormats) {
            const QString own = userDirectory() + '/' + sound::name(s) + '.' + ext;
            if (QFileInfo::exists(own)) {
                file = own;
                break;
            }
        }
        if (file.isEmpty())
            file = bundled(s);
        if (file.isEmpty()) {
            file = cache + '/' + sound::name(s) + ".wav";
            if (!QFileInfo::exists(file))
                writeWav(file, s, nullptr);
        }
        files_.insert(int(s), file);
        if (silent_)
            continue;
        // Resource paths (":/sounds/...") need the qrc: scheme as a URL.
        const QUrl url = file.startsWith(":/") ? QUrl("qrc" + file) : QUrl::fromLocalFile(file);
        if (file.endsWith(".wav", Qt::CaseInsensitive)) {
            auto *e = new QSoundEffect(this);
            e->setSource(url);
            effects_.insert(int(s), e);
        } else {
            if (!output_)
                output_ = new QAudioOutput(this);
            auto *p = new QMediaPlayer(this);
            p->setAudioOutput(output_);
            p->setSource(url);
            players_.insert(int(s), p);
        }
    }
    applyVolume();
}

void SoundPlayer::setEnabled(bool on)
{
    enabled_ = on;
    QSettings().setValue("sound/enabled", on);
}

void SoundPlayer::setVolume(int percent)
{
    volume_ = std::clamp(percent, 0, 100);
    QSettings().setValue("sound/volume", volume_);
    applyVolume();
}

void SoundPlayer::applyVolume()
{
    // Ears hear loudness logarithmically: a linear slider would do everything in its first quarter.
    const float v = float(QAudio::convertVolume(volume_ / 100.0, QAudio::LogarithmicVolumeScale,
                                                QAudio::LinearVolumeScale));
    for (QSoundEffect *e : effects_)
        e->setVolume(v);
    if (output_)
        output_->setVolume(v);
}

void SoundPlayer::play(Sound s)
{
    if (!enabled_ || volume_ == 0)
        return;
    lastPlayed_ = s;
    ++playCount_;
    if (QSoundEffect *e = effects_.value(int(s))) {
        e->play();
    } else if (QMediaPlayer *p = players_.value(int(s))) {
        p->setPosition(0);
        p->play();
    }
}

Sound SoundPlayer::endSoundFor(Result result, std::optional<Color> viewer)
{
    if (result == Result::Draw)
        return Sound::GameDraw;
    if (!viewer)
        return Sound::GameWin;
    const bool won = (result == Result::WhiteWins) == (*viewer == White);
    return won ? Sound::GameWin : Sound::GameLoss;
}

Sound SoundPlayer::soundFor(const Game &game, int ply)
{
    if (ply < 1 || ply > game.plyCount())
        return Sound::Move;
    const Position &before = game.positionAt(ply - 1), &after = game.positionAt(ply);
    const PlayedMove &pm = game.moves()[ply - 1];
    if (after.inCheck())
        return Sound::Check;
    const Piece moved = before.at(pm.move.from);
    if (typeOf(moved) == Pawn && typeOf(after.at(pm.move.to)) != Pawn)
        return Sound::Promote;
    if (pm.legal && typeOf(moved) == King && std::abs(fileOf(pm.move.to) - fileOf(pm.move.from)) == 2)
        return Sound::Castle;
    // Count pieces rather than look at the target square: covers en passant and anarchy.
    int piecesBefore = 0, piecesAfter = 0;
    for (Square sq = 0; sq < 64; ++sq) {
        piecesBefore += before.at(sq) != NoPiece;
        piecesAfter += after.at(sq) != NoPiece;
    }
    return piecesAfter < piecesBefore ? Sound::Capture : Sound::Move;
}
