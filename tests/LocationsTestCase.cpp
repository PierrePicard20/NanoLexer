// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DescriptionReader.h"
#include "checkLocations.h"
#include <NlLocationActionsLexer.h>
#include <NlLocationCharactersLexer.h>
#include <NlLocationLineStartLexer.h>
#include <NlLocationPairsLexer.h>
#include <NlLocationPushedEndLexer.h>
#include <NlLocationsLexer.h>
#include <NlLocationsSkipOneLexer.h>
#include <string>
#include <vector>

using namespace NanoLexer;

// %locations: getBeginLocation() and getEndLocation() give the line and column of the current lexeme, both starting at 1.
// The end is just after the last character. In each test, the expected locations stand next to the text of the lexeme.

namespace
{
    using Lexer = NlLocationsLexer<std::string>;
    using L = Lexer::Lexeme;

    // One lexeme per character: 'character', or 'line_end' for a character read as '\n'.
    using Characters = NlLocationCharactersLexer<std::string>;
    using C = Characters::Lexeme;
    using LineEnds = Characters::LineEnds;

    using Characters16 = NlLocationCharactersLexer<std::u16string>;
    using C16 = Characters16::Lexeme;

    // Actions that call less(), get() and unget(), and note the locations they see (getSeen()).
    using Actions = NlLocationActionsLexer<std::string>;
    using A = Actions::Lexeme;

    // ^#[a-z]+ is a directive, [#a-z]+ a text.
    using LineStart = NlLocationLineStartLexer<std::string>;
    using S = LineStart::Lexeme;
}

// ---- Turning the option on

TEST(LocationsTest, DirectiveTurnsTheOptionOnWithoutChangingTheAutomaton) {
    auto without = readDescription("%%\n[a-z]+ %name word\n", "test.nl");
    auto with = readDescription("%locations\n%%\n[a-z]+ %name word\n", "test.nl");
    ASSERT_TRUE(with.errors.empty()) << with.errors.front();
    ASSERT_FALSE(without.generator->hasLocations());
    ASSERT_TRUE(with.generator->hasLocations());

    without.generator->generateLexer();
    with.generator->generateLexer();
    ASSERT_EQ(without.generator->getDebugString(), with.generator->getDebugString());
}

TEST(LocationsTest, LibraryOption) {
    LexerGenerator generator("test");
    ASSERT_FALSE(generator.hasLocations());
    generator.setLocations(true);
    ASSERT_TRUE(generator.hasLocations());
    generator.setLocations(false);
    ASSERT_FALSE(generator.hasLocations());
}

TEST(LocationsTest, DirectiveErrorsAreLocated) {
    ASSERT_EQ((std::vector<std::string>{ "test.nl(2): duplicate %locations, already declared at line 1" }),
              readDescription("%locations\n%locations\n%%\na\n", "test.nl").errors);
    ASSERT_EQ((std::vector<std::string>{ "test.nl(1): %locations takes no argument" }),
              readDescription("%locations on\n%%\na\n", "test.nl").errors);
}

// ---- Lines and columns

// Blanks and line ends are ignored lexemes here: they are counted all the same.
TEST(LocationsTest, LexemesOnSeveralLines) {
    std::string text = "ab cd\n"
                       "\n"
                       "  ef";
    Lexer lexer(text);
    checkLocations<Lexer>(lexer, { {L::word_, "ab", "1:1", "1:3"},
                                   {L::word_, "cd", "1:4", "1:6"},
                                   {L::word_, "ef", "3:3", "3:5"},
                                   {L::eof_,  "",   "3:5", "3:5"} });
}

// The whole comment is one lexeme, read by a pushed context.
TEST(LocationsTest, LexemeCoveringSeveralLines) {
    std::string text = "a /* b\n"
                       "c */ d";
    Lexer lexer(text);
    checkLocations<Lexer>(lexer, { {L::word_,    "a",             "1:1", "1:2"},
                                   {L::comment_, "/* b\nc */",    "1:3", "2:5"},
                                   {L::word_,    "d",             "2:6", "2:7"},
                                   {L::eof_,     "",              "2:7", "2:7"} });
}

// "<-" is the beginning of "<->". By default, the unknown text includes the character that stopped the lexer, here the
// line end: the unknown lexeme ends at the beginning of the next line.
TEST(LocationsTest, UnknownTextHasALocation) {
    std::string text = "a\n<-\nb";
    Lexer lexer(text);
    checkLocations<Lexer>(lexer, { {L::word_,    "a",    "1:1", "1:2"},
                                   {L::unknown_, "<-\n", "2:1", "3:1"},
                                   {L::word_,    "b",    "3:1", "3:2"},
                                   {L::eof_,     "",     "3:2", "3:2"} });
}

// With %recovery char, each unknown lexeme is one character.
TEST(LocationsTest, UnknownTextOneCharacterAtATime) {
    using SkipOne = NlLocationsSkipOneLexer<std::string>;
    using O = SkipOne::Lexeme;
    std::string text = "a\n<-\nb";
    SkipOne lexer(text);
    checkLocations<SkipOne>(lexer, { {O::word_,    "a", "1:1", "1:2"},
                                     {O::unknown_, "<", "2:1", "2:2"},
                                     {O::unknown_, "-", "2:2", "2:3"},
                                     {O::word_,    "b", "3:1", "3:2"},
                                     {O::eof_,     "",  "3:2", "3:2"} });
}

TEST(LocationsTest, EmptyInputEndsAtItsBeginning) {
    std::string text;
    Lexer lexer(text);
    checkLocations<Lexer>(lexer, { {L::eof_, "", "1:1", "1:1"} });
}

// A final line end starts a last, empty line.
TEST(LocationsTest, EndOfTheInputAfterALineEnd) {
    std::string text = "ab\n";
    Lexer lexer(text);
    checkLocations<Lexer>(lexer, { {L::word_, "ab", "1:1", "1:3"},
                                   {L::eof_,  "",   "2:1", "2:1"} });
}

TEST(LocationsTest, EndOfTheInputWithoutALineEnd) {
    std::string text = "ab ";
    Lexer lexer(text);
    checkLocations<Lexer>(lexer, { {L::word_, "ab", "1:1", "1:3"},
                                   {L::eof_,  "",   "1:4", "1:4"} });
}

TEST(LocationsTest, StartLocationBeforeTheFirstLexeme) {
    std::string text = "ab";
    Lexer lexer(text);
    ASSERT_EQ("1:1", toText(lexer.getBeginLocation()));
    ASSERT_EQ("1:1", toText(lexer.getEndLocation()));

    Lexer fragment(text, { 3, 5 });
    ASSERT_EQ("3:5", toText(fragment.getBeginLocation()));
    ASSERT_EQ("3:5", toText(fragment.getEndLocation()));
}

// The location of a lexeme does not depend on the ones asked before it.
TEST(LocationsTest, AskingForSomeLexemesOnly) {
    std::string text = "ab\n"
                       "/*\n"
                       "*/ cd\n"
                       "ef";
    const std::vector<Located<Lexer>> expected = { {L::word_,    "ab",       "1:1", "1:3"},
                                                   {L::comment_, "/*\n*/",   "2:1", "3:3"},
                                                   {L::word_,    "cd",       "3:4", "3:6"},
                                                   {L::word_,    "ef",       "4:1", "4:3"},
                                                   {L::eof_,     "",         "4:3", "4:3"} };
    Lexer everyLexeme(text), everyOtherLexeme(text), lastLexemeOnly(text);
    checkLocations<Lexer>(everyLexeme, expected);
    checkLocations<Lexer>(everyOtherLexeme, expected, [](std::size_t i) { return i % 2 == 1; });
    checkLocations<Lexer>(lastLexemeOnly, expected, [&](std::size_t i) { return i == expected.size() - 1; });
}

// ---- Characters

// a, é, €, 😀: 1, 2, 3 and 4 bytes in UTF-8.
TEST(LocationsTest, ColumnCountsCharactersNotBytes) {
    std::string text = "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80";
    Characters lexer(text);
    checkLocations<Characters>(lexer, { {C::character_, "a",                "1:1", "1:2"},
                                        {C::character_, "\xC3\xA9",         "1:2", "1:3"},
                                        {C::character_, "\xE2\x82\xAC",     "1:3", "1:4"},
                                        {C::character_, "\xF0\x9F\x98\x80", "1:4", "1:5"},
                                        {C::eof_,       "",                 "1:5", "1:5"} });
}

// Each byte outside a valid UTF-8 sequence is one character: FF, and the sequence of € without its last byte.
TEST(LocationsTest, InvalidByteIsOneCharacter) {
    std::string text = "\xFF\xE2\x82" "a";
    Characters lexer(text);
    checkLocations<Characters>(lexer, { {C::character_, "\xFF", "1:1", "1:2"},
                                        {C::character_, "\xE2", "1:2", "1:3"},
                                        {C::character_, "\x82", "1:3", "1:4"},
                                        {C::character_, "a",    "1:4", "1:5"},
                                        {C::eof_,       "",     "1:5", "1:5"} });
}

// In UTF-16, 😀 is a surrogate pair: one character. A surrogate alone is one character too.
TEST(LocationsTest, SurrogatePairIsOneCharacter) {
    std::u16string pair = u"\xD83D\xDE00", lone = u"\xD83D";
    std::u16string text = pair + lone + u"a";
    Characters16 lexer(text);
    checkLocations<Characters16, std::u16string>(lexer, { {C16::character_, pair, "1:1", "1:2"},
                                                          {C16::character_, lone, "1:2", "1:3"},
                                                          {C16::character_, u"a", "1:3", "1:4"},
                                                          {C16::eof_,       u"",  "1:4", "1:4"} });
}

// With the option codeUnits, nothing is decoded: the two bytes of é are two characters.
TEST(LocationsTest, CodeUnitsCountsEachCodeUnit) {
    std::string text = "\xC3\xA9" "a";
    Characters lexer(text, {.codeUnits = true});
    checkLocations<Characters>(lexer, { {C::character_, "\xC3", "1:1", "1:2"},
                                        {C::character_, "\xA9", "1:2", "1:3"},
                                        {C::character_, "a",    "1:3", "1:4"},
                                        {C::eof_,       "",     "1:4", "1:4"} });
}

// A column is not a displayed width.
TEST(LocationsTest, TabIsOneCharacter) {
    std::string text = "\ta";
    Lexer lexer(text);
    checkLocations<Lexer>(lexer, { {L::word_, "a", "1:2", "1:3"},
                                   {L::eof_,  "",  "1:3", "1:3"} });
}

// The lexer does not skip a byte order mark: it is the character 1:1, and the text starts at 1:2.
TEST(LocationsTest, ByteOrderMarkIsOneCharacter) {
    std::string text = "\xEF\xBB\xBF" "a";
    Characters lexer(text);
    checkLocations<Characters>(lexer, { {C::character_, "\xEF\xBB\xBF", "1:1", "1:2"},
                                        {C::character_, "a",            "1:2", "1:3"},
                                        {C::eof_,       "",             "1:3", "1:3"} });
}

// ---- Line ends

// By default only '\n' ends a line: a '\r' is a character of the line, even alone.
TEST(LocationsTest, CarriageReturnIsAnOrdinaryCharacterByDefault) {
    std::string text = "\r\na\rb";
    Characters lexer(text);
    checkLocations<Characters>(lexer, { {C::character_, "\r", "1:1", "1:2"},
                                        {C::line_end_,  "\n", "1:2", "2:1"},
                                        {C::character_, "a",  "2:1", "2:2"},
                                        {C::character_, "\r", "2:2", "2:3"},
                                        {C::character_, "b",  "2:3", "2:4"},
                                        {C::eof_,       "",   "2:4", "2:4"} });
}

// "\r\n" is one line end; the '\r' alone is still an ordinary character.
TEST(LocationsTest, LineEndCrLf) {
    std::string text = "\r\na\rb";
    Characters lexer(text, {.lineEnds = LineEnds::CrLf});
    checkLocations<Characters>(lexer, { {C::line_end_,  "\r\n", "1:1", "2:1"},
                                        {C::character_, "a",    "2:1", "2:2"},
                                        {C::character_, "\r",   "2:2", "2:3"},
                                        {C::character_, "b",    "2:3", "2:4"},
                                        {C::eof_,       "",     "2:4", "2:4"} });
}

// With Cr alone, "\r\n" is cut between two lexemes, but ends one line only: its '\r' is followed by '\n'.
TEST(LocationsTest, LineEndCr) {
    std::string text = "\r\na\rb";
    Characters lexer(text, {.lineEnds = LineEnds::Cr});
    checkLocations<Characters>(lexer, { {C::character_, "\r", "1:1", "1:2"},
                                        {C::line_end_,  "\n", "1:2", "2:1"},
                                        {C::character_, "a",  "2:1", "2:2"},
                                        {C::line_end_,  "\r", "2:2", "3:1"},
                                        {C::character_, "b",  "3:1", "3:2"},
                                        {C::eof_,       "",   "3:2", "3:2"} });
}

// NEL, U+0085
TEST(LocationsTest, LineEndNel) {
    std::string text = "\xC2\x85" "a";
    Characters lexer(text, {.lineEnds = LineEnds::Nel});
    checkLocations<Characters>(lexer, { {C::line_end_,  "\xC2\x85", "1:1", "2:1"},
                                        {C::character_, "a",        "2:1", "2:2"},
                                        {C::eof_,       "",         "2:2", "2:2"} });
}

// LS and PS, U+2028 and U+2029
TEST(LocationsTest, LineEndLsPs) {
    std::string text = "\xE2\x80\xA8\xE2\x80\xA9" "a";
    Characters lexer(text, {.lineEnds = LineEnds::LsPs});
    checkLocations<Characters>(lexer, { {C::line_end_,  "\xE2\x80\xA8", "1:1", "2:1"},
                                        {C::line_end_,  "\xE2\x80\xA9", "2:1", "3:1"},
                                        {C::character_, "a",            "3:1", "3:2"},
                                        {C::eof_,       "",             "3:2", "3:2"} });
}

TEST(LocationsTest, LineEndVtFf) {
    std::string text = "\v\fa";
    Characters lexer(text, {.lineEnds = LineEnds::VtFf});
    checkLocations<Characters>(lexer, { {C::line_end_,  "\v", "1:1", "2:1"},
                                        {C::line_end_,  "\f", "2:1", "3:1"},
                                        {C::character_, "a",  "3:1", "3:2"},
                                        {C::eof_,       "",   "3:2", "3:2"} });
}

// ---- When the end of the lexeme moves

// "1..\n" is shortened to "1" by less(1): the ".." and the line end are lexed again.
TEST(LocationsTest, AfterLess) {
    std::string text = "1..\n2";
    Actions lexer(text);
    checkLocations<Actions>(lexer, { {A::open_range_, "1",  "1:1", "1:2"},
                                     {A::dot_,        ".",  "1:2", "1:3"},
                                     {A::dot_,        ".",  "1:3", "1:4"},
                                     {A::line_end_,   "\n", "1:4", "2:1"},
                                     {A::number_,     "2",  "2:1", "2:2"},
                                     {A::eof_,        "",   "2:2", "2:2"} });
}

// The action of ` reads up to the next one with get(), over a line end.
TEST(LocationsTest, AfterGet) {
    std::string text = "`a\nb` c";
    Actions lexer(text);
    checkLocations<Actions>(lexer, { {A::raw_,  "`a\nb`", "1:1", "2:3"},
                                     {A::word_, "c",      "2:4", "2:5"},
                                     {A::eof_,  "",       "2:5", "2:5"} });
}

// The action of ; reads up to the line end, then gives it back with unget().
TEST(LocationsTest, AfterUnget) {
    std::string text = ";ab\nc";
    Actions lexer(text);
    checkLocations<Actions>(lexer, { {A::remark_,   ";ab", "1:1", "1:4"},
                                     {A::line_end_, "\n",  "1:4", "2:1"},
                                     {A::word_,     "c",   "2:1", "2:2"},
                                     {A::eof_,      "",    "2:2", "2:2"} });
}

// [a-z]+/\n= : the line end and the = are given back.
TEST(LocationsTest, AfterATrailingContext) {
    std::string text = "ab\n=";
    Actions lexer(text);
    checkLocations<Actions>(lexer, { {A::key_,      "ab", "1:1", "1:3"},
                                     {A::line_end_, "\n", "1:3", "2:1"},
                                     {A::equals_,   "=",  "2:1", "2:2"},
                                     {A::eof_,      "",   "2:2", "2:2"} });
}

// "1\n..a" looks like the range "1\n..5" up to the a: the lexer goes back to "1", over the line end.
TEST(LocationsTest, AfterARollback) {
    std::string text = "1\n..a";
    Actions lexer(text);
    checkLocations<Actions>(lexer, { {A::number_,   "1",  "1:1", "1:2"},
                                     {A::line_end_, "\n", "1:2", "2:1"},
                                     {A::dot_,      ".",  "2:1", "2:2"},
                                     {A::dot_,      ".",  "2:2", "2:3"},
                                     {A::word_,     "a",  "2:3", "2:4"},
                                     {A::eof_,      "",   "2:4", "2:4"} });
}

// "(\n1" looks like "(\n=" up to the 1: the lexer goes back to "(", over the line end, then reads the group.
TEST(LocationsTest, AfterARollbackToAPushingRule) {
    std::string text = "(\n1) a";
    Actions lexer(text);
    checkLocations<Actions>(lexer, { {A::group_, "(\n1)", "1:1", "2:3"},
                                     {A::word_,  "a",     "2:4", "2:5"},
                                     {A::eof_,   "",      "2:5", "2:5"} });
}

// The same rollback inside a pushed context: "1\n..)" is not a range.
TEST(LocationsTest, AfterARollbackInAPushedContext) {
    std::string text = "(1\n..) a";
    Actions lexer(text);
    checkLocations<Actions>(lexer, { {A::group_, "(1\n..)", "1:1", "2:4"},
                                     {A::word_,  "a",       "2:5", "2:6"},
                                     {A::eof_,   "",        "2:6", "2:6"} });
}

// ---- In the actions

// Rule, default (the word), unknown and eof actions: both locations.
TEST(LocationsTest, MainContextActionsSeeBothLocations) {
    std::string text = "ab\n?";
    Actions lexer(text);
    while (lexer.lex() != A::eof_)
        ;
    ASSERT_EQ("default 1:1-1:3;line_end 1:3-2:1;unknown 2:1-2:2;eof 2:2-2:2;", lexer.getSeen());
}

// In a pushed context, the beginning is the one of the whole lexeme, here the "(", for every action.
TEST(LocationsTest, PushedContextActionsSeeTheBeginningOfTheWholeLexeme) {
    std::string text = " (1\n2)";
    Actions lexer(text);
    ASSERT_EQ(A::group_, lexer.lex());
    ASSERT_EQ("item 1:2;item 1:2;group 1:2-2:3;", lexer.getSeen());
}

// The <<UNKNOWN>> action of the pushed context, on the !, then the one of the main context.
TEST(LocationsTest, PushedContextUnknownActionSeesTheBeginningOfTheWholeLexeme) {
    std::string text = "\n (!";
    Actions lexer(text);
    ASSERT_EQ(A::line_end_, lexer.lex());
    ASSERT_EQ(A::unknown_, lexer.lex());
    ASSERT_EQ("line_end 1:1-2:1;failure 2:2;unknown 2:2-2:4;", lexer.getSeen());
}

// Location created = getBeginLocation(); in the %state block
TEST(LocationsTest, StateMemberInitializedWithTheStartLocation) {
    std::string text = "ab";
    Actions lexer(text, { 3, 5 });
    ASSERT_EQ("3:5", toText(lexer.getCreated()));
    ASSERT_EQ("3:5", toText(lexer.getCreatedEnd()));
}

// ---- Start location

// The input is a fragment that begins at 3:5 in a larger text.
TEST(LocationsTest, StartColumnAppliesToFirstLineOnly) {
    std::string text = "ab\ncd";
    Lexer lexer(text, { 3, 5 });
    checkLocations<Lexer>(lexer, { {L::word_, "ab", "3:5", "3:7"},
                                   {L::word_, "cd", "4:1", "4:3"},
                                   {L::eof_,  "",   "4:3", "4:3"} });
}

TEST(LocationsTest, StartLocationWithOptions) {
    std::string text = "ab\rcd";
    Characters lexer(text, {.lineEnds = LineEnds::Cr}, { 3, 5 });
    checkLocations<Characters>(lexer, { {C::character_, "a",  "3:5", "3:6"},
                                        {C::character_, "b",  "3:6", "3:7"},
                                        {C::line_end_,  "\r", "3:7", "4:1"},
                                        {C::character_, "c",  "4:1", "4:2"},
                                        {C::character_, "d",  "4:2", "4:3"},
                                        {C::eof_,       "",   "4:3", "4:3"} });
}

// Column 1 is the beginning of a line, whatever the line: the first #a is a directive.
TEST(LocationsTest, LineStartRuleMatchesAtStartColumnOne) {
    std::string text = "#a\n#b";
    LineStart lexer(text, { 3, 1 });
    checkLocations<LineStart>(lexer, { {S::directive_, "#a", "3:1", "3:3"},
                                       {S::directive_, "#b", "4:1", "4:3"},
                                       {S::eof_,       "",   "4:3", "4:3"} });
}

// Column 5 is the middle of a line: the first #a is only a text. The next line is an ordinary one.
TEST(LocationsTest, LineStartRuleDoesNotMatchAtStartColumnFive) {
    std::string text = "#a\n#b";
    LineStart lexer(text, { 3, 5 });
    checkLocations<LineStart>(lexer, { {S::text_,      "#a", "3:5", "3:7"},
                                       {S::directive_, "#b", "4:1", "4:3"},
                                       {S::eof_,       "",   "4:3", "4:3"} });
}

// The anchor $ does not depend on the start location.
TEST(LocationsTest, LineEndRuleMatchesWhateverTheStartColumn) {
    std::string text = "a.\nb.";
    LineStart lexer(text, { 3, 5 });
    checkLocations<LineStart>(lexer, { {S::last_, "a.", "3:5", "3:7"},
                                       {S::last_, "b.", "4:1", "4:3"},
                                       {S::eof_,  "",   "4:3", "4:3"} });
}

// ---- Comparison with a reference: every text of 1 to 3 characters among those below, with every mask of line ends.

namespace
{
    // The value the lexer gives to the byte FF, which is never valid in UTF-8; a lone surrogate in UTF-16.
    constexpr char32_t invalidByte = 0xDCFF;

    void append(std::string& text, char32_t c)
    {
        if (c == invalidByte)
            text += '\xFF';
        else if (c < 0x80)
            text += (char)c;
        else if (c < 0x800)
            text += { (char)(0xC0 | c >> 6), (char)(0x80 | (c & 0x3F)) };
        else if (c < 0x10000)
            text += { (char)(0xE0 | c >> 12), (char)(0x80 | (c >> 6 & 0x3F)), (char)(0x80 | (c & 0x3F)) };
        else
            text += { (char)(0xF0 | c >> 18), (char)(0x80 | (c >> 12 & 0x3F)), (char)(0x80 | (c >> 6 & 0x3F)), (char)(0x80 | (c & 0x3F)) };
    }

    void append(std::u16string& text, char32_t c)
    {
        if (c < 0x10000)
            text += (char16_t)c;
        else
            text += { (char16_t)(0xD800 + (c - 0x10000 >> 10)), (char16_t)(0xDC00 + (c - 0x10000 & 0x3FF)) };
    }

    // The location of each position of the text that begins a character, and of its end; "" inside a character.
    // The text is built from its code points: nothing is decoded here.
    template <typename String>
    std::vector<std::string> referenceLocations(const std::u32string& characters, unsigned lineEnds, String& text)
    {
        // the bits of the enum LineEnds
        const bool crLf = lineEnds & 1, cr = lineEnds & 2, nel = lineEnds & 4, lsPs = lineEnds & 8, vtFf = lineEnds & 16;
        std::vector<std::string> locations;
        int line = 1, column = 1;
        for (std::size_t i = 0; i < characters.size(); i++)
        {
            const auto c = characters[i];
            const bool beforeLf = i + 1 < characters.size() && characters[i + 1] == U'\n';
            const bool afterCr = i > 0 && characters[i - 1] == U'\r';
            // the '\n' of a "\r\n" read as one character
            locations.push_back(crLf && c == U'\n' && afterCr ? "" : std::to_string(line) + ":" + std::to_string(column));
            append(text, c);
            locations.resize(text.size());
            if (c == U'\n' || (cr && c == U'\r' && !beforeLf) || (nel && c == 0x85) || (lsPs && (c == 0x2028 || c == 0x2029))
                || (vtFf && (c == 0x0B || c == 0x0C)))
                line++, column = 1;
            else
                column++;
        }
        locations.push_back(std::to_string(line) + ":" + std::to_string(column));
        return locations;
    }

    // Lexemes of one or two characters: their ends are positions of the reference.
    template <typename String>
    void compareWithReference(const std::u32string& characters, unsigned lineEnds)
    {
        using Pairs = NlLocationPairsLexer<String>;
        String text;
        const auto reference = referenceLocations(characters, lineEnds, text);
        Pairs lexer(text, {.lineEnds = typename Pairs::LineEnds(lineEnds)});
        std::size_t position = 0;
        typename Pairs::Lexeme lexeme;
        do
        {
            lexeme = lexer.lex();
            const auto end = position + lexer.getMatchLength();
            ASSERT_EQ(reference[position], toText(lexer.getBeginLocation())) << "in " << quoted(text) << " at " << position << ", line ends " << lineEnds;
            ASSERT_EQ(reference[end], toText(lexer.getEndLocation())) << "in " << quoted(text) << " at " << end << ", line ends " << lineEnds;
            position = end;
        } while (lexeme != Pairs::Lexeme::eof_);
        ASSERT_EQ(text.size(), position);
    }

    template <typename String>
    void compareAllTextsWithReference()
    {
        const std::u32string alphabet = { U'a', U'\r', U'\n', 0x0B, 0x85, 0xE9, 0x2028, 0x1F600, invalidByte };
        std::vector<std::u32string> texts = { U"" };
        for (std::size_t i = 0; i < texts.size(); i++)
        {
            for (unsigned lineEnds = 0; lineEnds < 32; lineEnds++)     // every mask of the 5 bits
                ASSERT_NO_FATAL_FAILURE(compareWithReference<String>(texts[i], lineEnds));
            if (texts[i].size() < 3)
                for (auto c : alphabet)
                    texts.push_back(texts[i] + c);
        }
        ASSERT_EQ(1u + 9 + 81 + 729, texts.size());
    }
}

TEST(LocationsTest, AgreesWithTheReferenceInUtf8) {
    compareAllTextsWithReference<std::string>();
}

TEST(LocationsTest, AgreesWithTheReferenceInUtf16) {
    compareAllTextsWithReference<std::u16string>();
}

#ifndef NDEBUG
// ---- Asserts

// getEndLocation() reads the lexeme again from its beginning: too slow for the action of each match of a long lexeme.
TEST(LocationsTest, EndLocationInAPushedContextActionFailsAnAssert) {
    std::string text = "(a)";
    NlLocationPushedEndLexer<std::string> lexer(text);
    ASSERT_DEATH(lexer.lex(), "getEndLocation\\(\\) in a pushed-context action");
}

// The text "(1" is unknown in the group: its <<UNKNOWN>> action calls getEndLocation().
TEST(LocationsTest, EndLocationInAPushedContextUnknownActionFailsAnAssert) {
    std::string text = "(1";
    NlLocationPushedEndLexer<std::string> lexer(text);
    ASSERT_DEATH(lexer.lex(), "getEndLocation\\(\\) in a pushed-context action");
}

TEST(LocationsTest, StartLocationBeforeOneFailsAnAssert) {
    std::string text = "a";
    ASSERT_DEATH(Lexer(text, { 0, 1 }), "start location is before 1:1");
    ASSERT_DEATH(Lexer(text, { 1, 0 }), "start location is before 1:1");
}
#endif
