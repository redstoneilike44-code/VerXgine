// Engine configurations and their JSON file (~/.config/verxgine/engines.json).
#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

struct EngineConfig {
    QString name;              // shown in the GUI; unique within the store
    QString command;           // absolute path to the executable
    QStringList arguments;
    QString workingDirectory;  // empty: the executable's own directory
    QMap<QString, QString> options;  // UCI option values to set at startup

    QString effectiveWorkingDirectory() const;
};

class EngineStore {
public:
    // Default path: ~/.config/verxgine/engines.json
    explicit EngineStore(const QString &path = defaultPath());
    static QString defaultPath();

    // Reads the file. If it does not exist yet, preloads the known engines
    // that are installed and writes the file, so the first run is useful.
    bool load(QString *error = nullptr);
    bool save(QString *error = nullptr) const;

    const QList<EngineConfig> &engines() const { return engines_; }
    QList<EngineConfig> &engines() { return engines_; }
    const EngineConfig *find(const QString &name) const;

    // Installed copies of VerXhess, Blunderbuss and Stockfish.
    static QList<EngineConfig> detectDefaults();

private:
    QString path_;
    QList<EngineConfig> engines_;
};
