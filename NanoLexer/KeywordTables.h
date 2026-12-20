#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace RegularExpression
{
    class BaseLexerTreeNode;

    // The only text a regular expression matches, or nothing when it may match several texts (or none). Recognizes
    // sequences of single characters, however they are written: if, "if", i(f), [i]f. Conservative: an expression
    // matching one text in a less direct way (a|a) is said to match several.
    std::optional<std::u32string> singleText(const BaseLexerTreeNode* node);

    // The ids of the rules matching exactly 'text', in increasing order, read on the positions of 'root', the tree of a
    // context (each rule ending with its EndNode), whose first, last and next positions are computed. A rule r/s
    // matches when r s does; a rule r$ never does, its line end being part of its tree; the anchor '^' is ignored.
    std::vector<int> rulesMatching(const BaseLexerTreeNode& root, const std::u32string& text);

    // A main-context rule, as the keyword tables see it.
    struct KeywordCandidate
    {
        int         id;
        std::string name;
        // the only text matched by the rule (r s for a rule r/s, r for a rule r$), if it matches only one
        std::optional<std::u32string> text;
        bool        push = false;
        bool        trailingContext = false;    // a rule r/s
        bool        lineEnd = false;            // a rule r$
        bool        lineStart = false;          // a rule ^r
    };

    // The keywords recognized by a table lookup on the match of their host rule (see GLOSSARY.md: Keyword, Host rule).
    struct KeywordFolding
    {
        std::map<int, std::vector<int>>             tables;     // host rule id => ids of its keywords, increasing
        std::vector<std::pair<int, std::string>>    infos;      // rule id => why the rule stays in the automaton
    };

    // Chooses the keywords of the main context whose tree is 'root' and whose rules are 'rules'. Computes the
    // positions of 'root'. A rule matching a single text w is folded into the first rule after it matching w, its host
    // rule, when no rule before it matches w, w is printable ASCII, and neither the rule nor its host has a push, a
    // trailing context or an anchor. A rule that could have a host but is not folded gets an information message.
    KeywordFolding foldKeywords(BaseLexerTreeNode& root, const std::vector<KeywordCandidate>& rules);
}
