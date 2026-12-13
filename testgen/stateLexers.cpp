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
}

void genStateLexers()
{
    genLineCountingLexer("Rollback", true, LexerGenerator::UnknownRecovery::SkipAttempt);
    genLineCountingLexer("SkipAttempt", false, LexerGenerator::UnknownRecovery::SkipAttempt);
    genLineCountingLexer("SkipOneChar", false, LexerGenerator::UnknownRecovery::SkipOneChar);
}
