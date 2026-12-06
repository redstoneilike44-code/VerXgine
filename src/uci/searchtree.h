// The search tree VerXhess prints with its ShowTree option: after every finished
// depth, one line "info string vxtree {json}" with the top plies it really walked.
#pragma once

#include <QString>

#include <optional>
#include <vector>

struct SearchTree {
    struct Node {
        int parent = -1;     // index of the parent node, -1 for the root
        QString move;        // UCI move that leads here ("" for the root)
        int score = 0;       // from the side to move AT this node (negamax), root: the search score
        int bound = 0;       // 0 = exact, 1 = cut early (at least this good), 2 = no better than
        int visits = 0;      // positions searched below this one
        int ply = 0;         // 0 = root
    };
    int depth = 0;
    int score = 0;           // root score, from the engine's side
    std::vector<Node> nodes; // parents always come before their children

    static constexpr int MateLimit = 48000;  // |score| above this is a forced mate (VerXhess)
    static constexpr const char *Prefix = "vxtree ";

    // `text` is the "info string" payload ("vxtree {...}"). Empty if it is not a tree
    // or is malformed (a cut-off line must never crash the panel).
    static std::optional<SearchTree> parse(const QString &text);

    // Score of node i from the root side's point of view (the engine's).
    int engineScore(int i) const { return nodes[i].ply % 2 == 0 ? nodes[i].score : -nodes[i].score; }
};
