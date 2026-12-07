#include "Pipeline.h"
#include "WebServer.h"
#include <fstream>
#include <iostream>

namespace
{
void usage()
{
    std::cout << "Usage: log_analyzer <file> [options]\n"
                 "       log_analyzer --gui [port]      graphical interface in the browser (default port 8080)\n"
                 "  --format default|bracket        log line format (default: default)\n"
                 "  --level ERROR,WARNING           keep only these levels\n"
                 "  --grep <regex>                  keep messages matching regex\n"
                 "  --exclude <regex>               drop messages matching regex\n"
                 "  --from \"YYYY-MM-DD HH:MM:SS\"    start time (inclusive)\n"
                 "  --to   \"YYYY-MM-DD HH:MM:SS\"    end time (inclusive)\n"
                 "  --report text|csv|html          output type (default: text)\n"
                 "  --out <file>                    write report to file instead of console\n"
                 "  --ai claude|gemini|ollama       also ask an AI model (key in ANTHROPIC_API_KEY / GEMINI_API_KEY; ollama is local)\n";
}
}

int main(int argc, char** argv)
{
    if (argc < 2 || std::string(argv[1]) == "--help")
    {
        usage();
        return argc < 2 ? 1 : 0;
    }

    try
    {
        if (std::string(argv[1]) == "--gui")
            return WebServer(argc > 2 ? std::stoi(argv[2]) : 8080).run();

        std::string file = argv[1], outFile;
        Options opt;
        for (int i = 2; i < argc; ++i)
        {
            std::string arg = argv[i];
            if (i + 1 >= argc)
                throw std::invalid_argument("Missing value for " + arg);
            std::string val = argv[++i];
            if (arg == "--format") opt.format = val;
            else if (arg == "--level") opt.levels = val;
            else if (arg == "--grep") opt.grep = val;
            else if (arg == "--exclude") opt.exclude = val;
            else if (arg == "--from") opt.from = val;
            else if (arg == "--to") opt.to = val;
            else if (arg == "--report") opt.report = val;
            else if (arg == "--out") outFile = val;
            else if (arg == "--ai") opt.ai = val;
            else throw std::invalid_argument("Unknown option " + arg);
        }

        std::ifstream in(file);
        if (!in)
            throw std::runtime_error("Cannot open " + file);

        std::string warnings;
        if (outFile.empty())
            runPipeline(opt, in, std::cout, warnings);
        else
        {
            std::ofstream out(outFile);
            if (!out)
                throw std::runtime_error("Cannot write " + outFile);
            runPipeline(opt, in, out, warnings);
            std::cout << "Report written to " << outFile << "\n";
        }
        if (!warnings.empty())
            std::cerr << "Warning: " << warnings;
    }
    catch (const std::exception& ex)
    {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}
