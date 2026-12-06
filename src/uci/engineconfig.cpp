#include "uci/engineconfig.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

QString EngineConfig::effectiveWorkingDirectory() const
{
    // Engines often look for files (nets, books) next to themselves.
    return workingDirectory.isEmpty() ? QFileInfo(command).absolutePath() : workingDirectory;
}

EngineStore::EngineStore(const QString &path) : path_(path) {}

QString EngineStore::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + "/verxgine/engines.json";
}

const EngineConfig *EngineStore::find(const QString &name) const
{
    for (const EngineConfig &e : engines_)
        if (e.name == name)
            return &e;
    return nullptr;
}

bool EngineStore::load(QString *error)
{
    engines_.clear();
    QFile f(path_);
    if (!f.exists()) {
        engines_ = detectDefaults();
        return save(error);
    }
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &parseError);
    if (doc.isNull()) {
        if (error)
            *error = parseError.errorString();
        return false;
    }
    for (const QJsonValue &v : doc.object().value("engines").toArray()) {
        QJsonObject o = v.toObject();
        EngineConfig e;
        e.name = o.value("name").toString();
        e.command = o.value("command").toString();
        for (const QJsonValue &a : o.value("arguments").toArray())
            e.arguments << a.toString();
        e.workingDirectory = o.value("workingDirectory").toString();
        QJsonObject opts = o.value("options").toObject();
        for (auto it = opts.begin(); it != opts.end(); ++it)
            e.options.insert(it.key(), it.value().toString());
        if (!e.name.isEmpty() && !e.command.isEmpty())
            engines_ << e;
    }
    return true;
}

bool EngineStore::save(QString *error) const
{
    QDir().mkpath(QFileInfo(path_).absolutePath());
    QJsonArray list;
    for (const EngineConfig &e : engines_) {
        QJsonObject o;
        o["name"] = e.name;
        o["command"] = e.command;
        o["arguments"] = QJsonArray::fromStringList(e.arguments);
        o["workingDirectory"] = e.workingDirectory;
        QJsonObject opts;
        for (auto it = e.options.begin(); it != e.options.end(); ++it)
            opts[it.key()] = it.value();
        o["options"] = opts;
        list.append(o);
    }
    // QSaveFile writes to a temp file and renames, so a crash never leaves half a config.
    QSaveFile f(path_);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(QJsonObject{{"engines", list}}).toJson());
    if (!f.commit()) {
        if (error)
            *error = f.errorString();
        return false;
    }
    return true;
}

QList<EngineConfig> EngineStore::detectDefaults()
{
    QList<EngineConfig> found;
    const QString home = QDir::homePath();
    auto add = [&](const QString &name, const QString &path, const QMap<QString, QString> &options = {}) {
        QFileInfo fi(path);
        if (!fi.isFile() || !fi.isExecutable())
            return;
        QString canonical = fi.canonicalFilePath();
        for (const EngineConfig &e : found)
            if (QFileInfo(e.command).canonicalFilePath() == canonical)
                return;
        found << EngineConfig{name, fi.absoluteFilePath(), {}, {}, options};
    };

    add("VerXhess", home + "/Claude's home/VerXhess-repo/verxhess", {{"Threads", "4"}, {"Hash", "512"}});
    add("Blunderbuss", home + "/Claude's home/VerXhess-repo/tools/blunderbuss.sh");

    // A self-built Stockfish lives somewhere below ~/stockfish (e.g. src/.../src/stockfish).
    const int before = found.size();
    QDirIterator it(home + "/stockfish", QDir::Files | QDir::Executable, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QFileInfo fi(it.next());
        if (fi.fileName().compare("stockfish", Qt::CaseInsensitive) == 0) {
            add("Stockfish", fi.absoluteFilePath());
            break;
        }
    }
    const bool haveOwnBuild = found.size() > before;
    QString onPath = QStandardPaths::findExecutable("stockfish");
    if (!onPath.isEmpty())
        add(haveOwnBuild ? "Stockfish (system)" : "Stockfish", onPath);
    return found;
}
