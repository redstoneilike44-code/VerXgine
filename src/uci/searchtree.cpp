#include "uci/searchtree.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

std::optional<SearchTree> SearchTree::parse(const QString &text)
{
    if (!text.startsWith(Prefix))
        return std::nullopt;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(text.mid(int(qstrlen(Prefix))).toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return std::nullopt;
    const QJsonObject o = doc.object();
    SearchTree t;
    t.depth = o.value("depth").toInt();
    t.score = o.value("score").toInt();
    const QJsonArray nodes = o.value("nodes").toArray();
    t.nodes.reserve(nodes.size());
    for (const QJsonValue &v : nodes) {
        const QJsonArray a = v.toArray();
        if (a.size() < 6)
            return std::nullopt;
        Node n;
        n.parent = a[0].toInt();
        n.move = a[1].toString();
        n.score = a[2].toInt();
        n.bound = a[3].toInt();
        n.visits = a[4].toInt();
        n.ply = a[5].toInt();
        // Parents first, plies 0..4: anything else would break the drawing code.
        const int i = int(t.nodes.size());
        if ((i == 0) != (n.parent < 0) || n.parent >= i || n.ply < 0 || n.ply > 8)
            return std::nullopt;
        t.nodes.push_back(n);
    }
    if (t.nodes.empty())
        return std::nullopt;
    return t;
}
