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

        // Each character is a single code unit in every encoding the generated lexer reads (an ASCII value is never part
        // of a UTF-8 sequence nor of a surrogate pair), and none is a line end, whatever the options: a match has the
        // positions of the text exactly when it has its characters.
        bool isPrintableAscii(const std::u32string& text)
        {
            return std::all_of(text.begin(), text.end(), [](char32_t c) { return c >= 0x20 && c <= 0x7E; });
        }
    }

    std::optional<WrittenText> writtenText(const BaseLexerTreeNode* node)
    {
        if (dynamic_cast<const LineEndNode*>(node))
            return std::nullopt;
        if (auto leaf = dynamic_cast<const LeafNode*>(node))
        {
            if (auto c = singleCharacter(leaf->getVal()))
                return WrittenText{ std::u32string(1, *c) };
            if (auto c = leaf->getWritten())
                return WrittenText{ std::u32string(1, *c), true };
            return std::nullopt;
        }
        if (auto range = dynamic_cast<const RangeNode*>(node))
        {
            auto c = singleCharacter(range->getVal());
            return c ? std::optional<WrittenText>(WrittenText{ std::u32string(1, *c) }) : std::nullopt;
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
                whole.text += part->text;
                whole.caseInsensitive |= part->caseInsensitive;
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

    std::vector<int> rulesMatching(const BaseLexerTreeNode& root, const std::u32string& text)
    {
        // the positions that may read the next character
        PositionSet positions(root.getFirstPos());
        for (auto c : text)
        {
            PositionSet next;
            for (auto* pos : positions)
            {
                if (contains(pos->getValuesSet(), (int)c))
                    next.insert(pos->getNextPos().begin(), pos->getNextPos().end());
            }
            positions = std::move(next);
            if (positions.empty())
                break;
        }
        std::vector<int> ids;
        for (auto* pos : positions)
        {
            if (auto end = dynamic_cast<const EndNode*>(pos))
                ids.push_back(end->getIdLexAccepted());
        }
        std::sort(ids.begin(), ids.end());
        return ids;
    }

    KeywordFolding foldKeywords(BaseLexerTreeNode& root, const std::vector<KeywordCandidate>& rules)
    {
        // LexerContext::ComputeLexer() computes them again on the trees of the rules left: the positions are sets, so
        // computing them twice on a tree gives the same sets
        root.computeFirstPos();
        root.computeLastPos();
        root.computeNextPos();

        std::map<int, const KeywordCandidate*> byId;
        for (const auto& rule : rules)
            byId.emplace(rule.id, &rule);
        // what keeps a rule, or the host rule of a keyword, from a keyword table
        auto obstacle = [](const KeywordCandidate& rule) -> std::string {
            if (rule.push)
                return "a push";
            if (rule.trailingContext)
                return "a trailing context";
            if (rule.lineEnd)
                return "an end-of-line anchor";
            if (rule.lineStart)
                return "a beginning-of-line anchor";
            return "";
        };

        KeywordFolding folding;
        for (const auto& rule : rules)
        {
            if (!rule.text || rule.text->empty())
                continue;
            auto ids = rulesMatching(root, *rule.text);
            // a rule before it matches its text: it is never accepted, a table would change nothing
            if (std::any_of(ids.begin(), ids.end(), [&](int id) { return id < rule.id; }))
                continue;
            auto hostId = std::find_if(ids.begin(), ids.end(), [&](int id) { return id > rule.id; });
            if (hostId == ids.end())
                continue;   // no other rule matches its text: not a keyword
            assert(byId.count(*hostId));    // every rule of the context is a candidate
            const auto& host = *byId.at(*hostId);
            std::string reason;
            if (rule.caseInsensitive)
                reason = "it is case-insensitive";
            else if (auto own = obstacle(rule); !own.empty())
                reason = "it has " + own;
            else if (!isPrintableAscii(*rule.text))
                reason = "its text has a character outside printable ASCII";
            else if (auto ofHost = obstacle(host); !ofHost.empty())
                reason = "the rule '" + host.name + "', which would match its text without it, has " + ofHost;
            if (reason.empty())
                folding.tables[host.id].push_back(rule.id);
            else
                folding.infos.emplace_back(rule.id, "rule '" + rule.name + "' stays in the automaton, not in a keyword table: " + reason);
        }
        return folding;
    }
}
