// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional permission for the generated lexers: see LICENSES/NanoLexer-exception.txt

#include <algorithm>
#include <cassert>

#include "KeywordTables.h"
#include "LexerBuilder.h"

namespace RegularExpression
{
    namespace
    {
        // The character of a set holding exactly one.
        std::optional<char32_t> singleCharacter(const Set* set)
        {
            if (auto interval = dynamic_cast<const Interval*>(set))
                return (interval->getMin() == interval->getMax()) ? std::optional<char32_t>(interval->getMin()) : std::nullopt;
            if (auto multiInterval = dynamic_cast<const MultiInterval*>(set))
            {
                const auto& intervals = multiInterval->getIntervals();
                if (intervals.size() == 1 && intervals.begin()->getMin() == intervals.begin()->getMax())
                    return intervals.begin()->getMin();
            }
            return std::nullopt;
        }

        // The characters of the set of a case-insensitive character: itself and its few case equivalents.
        std::u32string charactersOf(const Set* set)
        {
            std::u32string characters;
            auto add = [&](const Interval& interval) {
                for (char32_t c = interval.getMin(); c <= interval.getMax(); c++)
                    characters += c;
            };
            if (auto interval = dynamic_cast<const Interval*>(set))
                add(*interval);
            else if (auto multiInterval = dynamic_cast<const MultiInterval*>(set))
                std::for_each(multiInterval->getIntervals().begin(), multiInterval->getIntervals().end(), add);
            assert(!characters.empty());
            return characters;
        }

        WrittenText exactCharacter(char32_t c)
        {
            return { { { c, std::u32string(1, c) } } };
        }

        // Each character is a single code unit in every encoding the generated lexer reads (an ASCII value is never part
        // of a UTF-8 sequence nor of a surrogate pair), and none is a line end, whatever the options: a match has the
        // positions of the text exactly when it has its characters.
        bool isPrintableAscii(const std::u32string& text)
        {
            return std::all_of(text.begin(), text.end(), [](char32_t c) { return c >= 0x20 && c <= 0x7E; });
        }
    }

    void WrittenText::append(const WrittenText& other)
    {
        characters.insert(characters.end(), other.characters.begin(), other.characters.end());
    }

    std::u32string WrittenText::text() const
    {
        std::u32string text;
        for (const auto& character : characters)
            text += character.written;
        return text;
    }

    bool WrittenText::isCaseInsensitive() const
    {
        return std::any_of(characters.begin(), characters.end(), [](const Character& c) { return c.values.size() > 1; });
    }

    bool WrittenText::isWhollyCaseInsensitive() const
    {
        return isCaseInsensitive() && std::all_of(characters.begin(), characters.end(), [](const Character& c) {
            bool letter = (c.written >= U'a' && c.written <= U'z') || (c.written >= U'A' && c.written <= U'Z');
            return !letter || c.values.size() > 1;
        });
    }

    std::optional<WrittenText> writtenText(const BaseLexerTreeNode* node)
    {
        if (dynamic_cast<const LineEndNode*>(node))
            return std::nullopt;
        if (auto leaf = dynamic_cast<const LeafNode*>(node))
        {
            if (auto c = singleCharacter(leaf->getVal()))
                return exactCharacter(*c);
            if (auto c = leaf->getWritten())
                return WrittenText{ { { *c, charactersOf(leaf->getVal()) } } };
            return std::nullopt;
        }
        if (auto range = dynamic_cast<const RangeNode*>(node))
        {
            auto c = singleCharacter(range->getVal());
            return c ? std::optional<WrittenText>(exactCharacter(*c)) : std::nullopt;
        }
        if (dynamic_cast<const EmptyNode*>(node))
            return WrittenText();
        if (auto concat = dynamic_cast<const ConcatNode*>(node))
        {
            WrittenText whole;
            for (const auto* child : concat->getChildren())
            {
                auto part = writtenText(child);
                if (!part)
                    return std::nullopt;
                whole.append(*part);
            }
            return whole;
        }
        if (auto alternation = dynamic_cast<const OrNode*>(node))
        {
            // a group (r) may be an alternation of one
            if (alternation->getChildren().size() == 1)
                return writtenText(alternation->getChildren().front());
        }
        return std::nullopt;
    }

    std::set<std::vector<int>> rulesMatching(const BaseLexerTreeNode& root, const WrittenText& text)
    {
        // for the texts read so far, the positions that may read the next character: the texts leading to the same
        // positions are not told apart, so that 2^n case variants give a few elements
        std::set<PositionSet> reached{ root.getFirstPos() };
        for (const auto& character : text.characters)
        {
            std::set<PositionSet> nextReached;
            for (const auto& positions : reached)
                for (auto c : character.values)
                {
                    PositionSet next;
                    for (auto* pos : positions)
                    {
                        if (contains(pos->getValuesSet(), (int)c))
                            next.insert(pos->getNextPos().begin(), pos->getNextPos().end());
                    }
                    nextReached.insert(std::move(next));
                }
            reached = std::move(nextReached);
        }
        std::set<std::vector<int>> matching;
        for (const auto& positions : reached)
        {
            std::vector<int> ids;
            for (auto* pos : positions)
            {
                if (auto end = dynamic_cast<const EndNode*>(pos))
                    ids.push_back(end->getIdLexAccepted());
            }
            std::sort(ids.begin(), ids.end());
            matching.insert(std::move(ids));
        }
        return matching;
    }

    namespace
    {
        // What keeps a rule, or the host rule of a keyword, from a keyword table.
        std::string obstacle(const KeywordCandidate& rule)
        {
            if (rule.push)
                return "a push";
            if (rule.trailingContext)
                return "a trailing context";
            if (rule.lineEnd)
                return "an end-of-line anchor";
            if (rule.lineStart)
                return "a beginning-of-line anchor";
            return "";
        }

        // The choice of the keywords of a context (see foldKeywords()).
        class KeywordChooser
        {
        public:
            KeywordChooser(const BaseLexerTreeNode& root, const std::vector<KeywordCandidate>& rules)
                : m_root(root)
            {
                for (const auto& rule : rules)
                {
                    m_rules.emplace(rule.id, &rule);
                    if (rule.text && !rule.text->characters.empty())
                        m_matching.emplace(rule.id, rulesMatching(root, *rule.text));
                }
                for (const auto& [id, matching] : m_matching)
                {
                    if (std::all_of(matching.begin(), matching.end(), [id = id](const auto& ids) { return !ids.empty() && ids.front() < id; }))
                        m_matchedBefore.insert(id);
                }
            }

            KeywordFolding choose()
            {
                KeywordFolding folding;
                // from the last rule: the host rule of a keyword depends on the rules after it that are folded
                for (auto i = m_matching.rbegin(); i != m_matching.rend(); ++i)
                {
                    const auto& rule = *m_rules.at(i->first);
                    if (m_matchedBefore.count(rule.id) || !hasRuleAfter(rule))
                        continue;
                    int hostId = 0;
                    auto reason = reasonToStay(rule, i->second, hostId);
                    if (reason.empty())
                    {
                        m_folded.insert(rule.id);
                        folding.tables[hostId].push_back(rule.id);
                    }
                    else
                        folding.infos.emplace_back(rule.id, "rule '" + rule.name + "' stays in the automaton, not in a keyword table: " + reason);
                }
                for (auto& [hostId, keywordIds] : folding.tables)
                    std::reverse(keywordIds.begin(), keywordIds.end());
                std::reverse(folding.infos.begin(), folding.infos.end());
                return folding;
            }

        private:
            // A rule after 'rule' matches its text as written: without one, it is not a keyword.
            bool hasRuleAfter(const KeywordCandidate& rule) const
            {
                WrittenText asWritten;
                for (auto c : rule.text->text())
                    asWritten.append(exactCharacter(c));
                auto ids = *rulesMatching(m_root, asWritten).begin();
                return !ids.empty() && ids.back() > rule.id;
            }

            // An exact keyword before a case-insensitive one that matches its text: if the latter is folded, so is the
            // former, into the same host rule.
            bool isFoldedWithTheNextKeyword(int id) const
            {
                const auto& rule = *m_rules.at(id);
                return m_matching.count(id) && !rule.text->isCaseInsensitive() && !m_matchedBefore.count(id) && obstacle(rule).empty();
            }

            // Why 'rule' is not folded, or an empty string and its host rule. The rules after it are already decided.
            std::string reasonToStay(const KeywordCandidate& rule, const std::set<std::vector<int>>& matching, int& hostId) const
            {
                if (auto own = obstacle(rule); !own.empty())
                    return "it has " + own;
                if (!isPrintableAscii(rule.text->text()))
                    return "its text has a character outside printable ASCII";
                if (rule.text->isCaseInsensitive() && !rule.text->isWhollyCaseInsensitive())
                    return "it is only partly case-insensitive";
                std::set<int> hostIds;      // 0: a variant without host rule
                for (const auto& ids : matching)
                {
                    for (auto id : ids)
                        if (id < rule.id && !isFoldedWithTheNextKeyword(id))
                            return "the rule '" + m_rules.at(id)->name + "', before it, matches some of its case variants";
                    auto host = std::find_if(ids.begin(), ids.end(), [&](int id) { return id > rule.id && !m_folded.count(id); });
                    hostIds.insert(host == ids.end() ? 0 : *host);
                }
                if (hostIds.size() > 1)
                    return "its case variants do not all have the same host rule";
                hostId = *hostIds.begin();
                assert(hostId);     // a rule after it matches its text (hasRuleAfter()), and the last one is never folded
                const auto& host = *m_rules.at(hostId);
                if (auto ofHost = obstacle(host); !ofHost.empty())
                    return "the rule '" + host.name + "', which would match its text without it, has " + ofHost;
                return "";
            }

            const BaseLexerTreeNode&                    m_root;
            std::map<int, const KeywordCandidate*>      m_rules;
            std::map<int, std::set<std::vector<int>>>   m_matching;         // for each rule with a text (see rulesMatching())
            std::set<int>                               m_matchedBefore;    // rules before them match all their texts, anchors ignored: accepted at most out of these anchors
            std::set<int>                               m_folded;
        };
    }

    KeywordFolding foldKeywords(BaseLexerTreeNode& root, const std::vector<KeywordCandidate>& rules)
    {
        // LexerContext::ComputeLexer() computes them again on the trees of the rules left: the positions are sets, so
        // computing them twice on a tree gives the same sets
        root.computeFirstPos();
        root.computeLastPos();
        root.computeNextPos();
        return KeywordChooser(root, rules).choose();
    }
}
