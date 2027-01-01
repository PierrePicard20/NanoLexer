// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

// nanolex: generates a lexer from a description file (.nl).
// usage: nanolex <file.nl> [-o <output directory>] [-l <language>] [-Werror]
// -Werror: any warning fails the run (exit status 1) and no file is written.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include "DescriptionReader.h"

namespace
{
	int usage()
	{
		std::cerr << "usage: nanolex <file.nl> [-o <output directory>] [-l <language>] [-Werror]" << std::endl;
		return 2;
	}
}

int main(int argc, char* argv[])
{
	std::string input;
	std::string output = ".";
	std::string language = "cpp";
	bool warningsAsErrors = false;
	for (int i = 1; i < argc; i++)
	{
		std::string arg = argv[i];
		if (arg == "-Werror")
			warningsAsErrors = true;
		else if (arg == "-o" || arg == "-l")
		{
			if (i + 1 >= argc)
				return usage();
			(arg == "-o" ? output : language) = argv[++i];
		}
		else if (arg.empty() || arg[0] == '-' || !input.empty())
			return usage();
		else
			input = arg;
	}
	if (input.empty())
		return usage();

	std::ifstream file(input, std::ios::binary);
	if (!file)
	{
		std::cerr << NanoLexer::formatError(input, 0, "cannot open file") << std::endl;
		return 1;
	}
	std::ostringstream text;
	text << file.rdbuf();

	auto description = NanoLexer::readDescription(text.str(), input);
	for (const auto& error : description.errors)
		std::cerr << error << std::endl;
	for (const auto& warning : description.warnings)	// without -Werror, warnings do not change the exit code
		std::cerr << warning << std::endl;
	if (!description.generator)
		return 1;
	try
	{
		description.generator->generateLexer();
		// the messages of the build of the lexer, at the line of their rule
		auto printAtRule = [&](const std::string& context, const std::string& rule, const std::string& message) {
			auto line = description.ruleLines.find({ context, rule });
			std::cerr << NanoLexer::formatError(input, (line != description.ruleLines.end()) ? line->second : 0, message) << std::endl;
		};
		const auto& warnings = description.generator->getWarnings();
		for (const auto& warning : warnings)
			printAtRule(warning.contextName, warning.ruleName, "warning: " + warning.message);
		for (const auto& info : description.generator->getInfos())	// not warnings: -Werror ignores them
			printAtRule("", info.ruleName, "info: " + info.message);
		// once all the warnings are known, before any file is written
		if (warningsAsErrors && !(description.warnings.empty() && warnings.empty()))
		{
			std::cerr << NanoLexer::formatError(input, 0, "warnings treated as errors (-Werror)") << std::endl;
			return 1;
		}
		// generateFiles() resolves a relative path from the executable's directory: -o is relative to the current one
		description.generator->generateFiles(language, std::filesystem::absolute(output).string());
	}
	catch (const NanoLexer::NanoLexerException& e)
	{
		for (const auto& message : e.getMessages())
			std::cerr << NanoLexer::formatError(input, 0, message) << std::endl;
		return 1;
	}
	return 0;
}
