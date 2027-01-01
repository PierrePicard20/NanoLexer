// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lexgen.h"

namespace
{
    // Lexers counting the lines in the main context and in a pushed context Comment: their line count is in the lexer
    // state, so a rollback or a skipped unknown char undoes the counting of the abandoned text.
    void genLineCountingLexer(const std::string& name, bool withSlash, LexerGenerator::UnknownRecovery recovery)
    {
        try
        {
            LexerGenerator lexGen(name);

            lexGen.addStateMembers("            int line = 1;");
            lexGen.addPublicMembers("        inline int getLine() const {return current.line;}");
            lexGen.setUnknownRecovery(recovery);

            lexGen.addExpression("[a-z]+", "word");
            lexGen.addExpression("\\n", "new_line")
                ->addOnMatchCode("line++; return getAcceptedLexeme();");
            if (withSlash)
                lexGen.addExpression("\\/", "slash");
            lexGen.addExpression("\\/\\*", "comment")
                ->setPushContext("Comment");

            lexGen.newContext("Comment");
            lexGen.addExpression("\\n")
                ->addOnMatchCode("line++;");
            lexGen.addExpression("[^\\*\\n]+");
            lexGen.addExpression("\\*+[^\\*\\/\\n]");
            lexGen.addExpression("\\*+\\/")
                ->setPopAction();

            lexGen.generateLexer();
            lexGen.generateFiles("cpp", outputPath);
        }
        catch (const NanoLexerException& e)
        {
            for (const auto& msg : e.getMessages())
                std::cout << msg << std::endl;
            exit(1);
        }
    }

    // Lexer whose main context has a failure action, counting its failures, and rules longer than the pushing ones:
    // a tag "<a>" beside "<!--", a price "1.a>" beside the number "1" and "1.!5". Not possible in a .nl file, where
    // <<UNKNOWN>> is the unknown action in the main context.
    void genMainRollbackFailureLexer()
    {
        try
        {
            LexerGenerator lexGen("MainRollbackFailure");

            lexGen.addStateMembers("            int failures = 0;");
            lexGen.addPublicMembers("        inline int getFailures() const {return current.failures;}");

            lexGen.addExpression("<", "tag")
                ->setPushContext("Tag");
            lexGen.addVerbatimExpression("<!--", "comment_start");
            lexGen.addExpression("[0-9]", "number");
            lexGen.addExpression("[0-9]\\.", "price")
                ->setPushContext("Tag");
            lexGen.addExpression("[0-9]\\.![0-9]", "discount");
            lexGen.addOnCurrentContextFailure("failures++;");

            lexGen.newContext("Tag");
            lexGen.addExpression("[a-z!]");
            lexGen.addExpression(">")
                ->setPopAction();

            lexGen.generateLexer();
            lexGen.generateFiles("cpp", outputPath);
        }
        catch (const NanoLexerException& e)
        {
            for (const auto& msg : e.getMessages())
                std::cout << msg << std::endl;
            exit(1);
        }
    }
}

void genStateLexers()
{
    genMainRollbackFailureLexer();
    genLineCountingLexer("Rollback", true, LexerGenerator::UnknownRecovery::SkipAttempt);
    genLineCountingLexer("SkipAttempt", false, LexerGenerator::UnknownRecovery::SkipAttempt);
    genLineCountingLexer("SkipOneChar", false, LexerGenerator::UnknownRecovery::SkipOneChar);
}
