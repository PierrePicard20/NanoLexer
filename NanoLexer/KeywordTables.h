// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional permission for the generated lexers: see LICENSES/NanoLexer-exception.txt

#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace RegularExpression
{
    class BaseLexerTreeNode;

    // The text of a regular expression that is a sequence of single characters.
    struct WrittenText
    {
        // A character of the expression, with its case equivalents in a group (?i:...).
        struct Character
        {
            char32_t        written;
            std::u32string  values;     // the characters matched, 'written' included
        };
        std::vector<Character> characters;

        void append(const WrittenText& other);
        std::u32string text() const;            // as written: "If" for (?i:If)
        bool isCaseInsensitive() const;         // matches other texts than text()
        // every ASCII letter also matches its other case: true for (?i:utf8), not for (?i:end)If nor for an exact text
        // with a letter
        bool isWhollyCaseInsensitive() const;
    };

    // The text of a regular expression, or nothing when it is not a sequence of single characters, however they are
    // written: if, "if", i(f), [i]f, (?i:if). Conservative: an expression matching one text in a less direct way (a|a)
    // has none.
    std::optional<WrittenText> writtenText(const BaseLexerTreeNode* node);

    // The ids of the rules matching each text that 'text' matches, in increasing order: one element for each distinct list
    // of rules, not for each text. Read on the positions of 'root', the tree of a context (each rule ending with its
    // EndNode), whose first, last and next positions are computed. A rule r/s matches when r s does; a rule r$ never
    // does, its line end being part of its tree; the anchor '^' is ignored.
    std::set<std::vector<int>> rulesMatching(const BaseLexerTreeNode& root, const WrittenText& text);

    // A main-context rule, as the keyword tables see it.
    struct KeywordCandidate
    {
        int         id;
        std::string name;
        // the text of the rule (r s for a rule r/s, r for a rule r$), if it has one (see writtenText())
        std::optional<WrittenText> text;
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

    // Chooses the keywords of the main context whose tree is 'root' and whose rules are 'rules', by increasing id, without
    // its hidden rules (see LexerContext::findHiddenRules()). Computes the positions of 'root'. A rule
    // matching a single text, or a text and all its case variants, is folded into its host rule, the first rule after it
    // that matches the text and stays in the automaton, when:
    // - the text is printable ASCII;
    // - neither the rule nor its host has a push, a trailing context or an anchor;
    // - every case variant has this same host rule;
    // - no rule before it that stays in the automaton matches one of the variants.
    // A rule that could have a host but is not folded gets an information message, unless rules before it match all
    // its texts, their anchors being ignored: (?i:do) after ^[a-zA-Z]+ is accepted in the middle of a line, but gets none.
    KeywordFolding foldKeywords(BaseLexerTreeNode& root, const std::vector<KeywordCandidate>& rules);
}
