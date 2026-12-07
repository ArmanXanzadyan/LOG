#include "Pipeline.h"
#include "Analyzer.h"
#include "Diagnoser.h"
#include "Reporter.h"
#include <cctype>
#include <cstdlib>
#include <set>
#include <sstream>

namespace
{
std::set<std::string> splitLevels(const std::string& s)
{
    std::set<std::string> r;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ','))
    {
        for (auto& c : item)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (!item.empty())
            r.insert(item == "WARN" ? "WARNING" : item);
    }
    return r;
}
}

void runPipeline(const Options& opt, std::istream& in, std::ostream& out, std::string& warnings)
{
    auto filter = std::make_unique<AndFilter>();
    if (!opt.levels.empty())
        filter->add(std::make_unique<LevelFilter>(splitLevels(opt.levels)));
    if (!opt.grep.empty())
        filter->add(std::make_unique<RegexFilter>(opt.grep));
    if (!opt.exclude.empty())
        filter->add(std::make_unique<NotFilter>(std::make_unique<RegexFilter>(opt.exclude)));
    if (!opt.from.empty() || !opt.to.empty())
        filter->add(std::make_unique<TimeRangeFilter>(opt.from, opt.to));

    auto reporter = ReporterFactory::create(opt.report);
    Analyzer analyzer(ParserFactory::create(opt.format), std::move(filter));
    LevelCounter levels;
    HourlyCounter hours;
    TopMessages top;
    analyzer.subscribe(&levels);
    analyzer.subscribe(&hours);
    analyzer.subscribe(&top);
    AnalysisResult result = analyzer.run(in);

    Diagnosis diag = Diagnoser().run(result.allEntries);
    if (!opt.ai.empty())
    {
        const char* envName = opt.ai == "claude" ? "ANTHROPIC_API_KEY" : opt.ai == "gemini" ? "GEMINI_API_KEY" : nullptr;
        if (!envName && opt.ai != "ollama")
            throw std::invalid_argument("Unknown AI provider " + opt.ai);
        std::string key = opt.aiKey;
        if (key.empty() && envName && std::getenv(envName))
            key = std::getenv(envName);
        std::string err;
        if (envName && key.empty())
            warnings += std::string("No API key (enter it in the GUI or set ") + envName + "), AI step skipped\n";
        else if ((diag.aiText = askAI(opt.ai, result.allEntries, key, err)).empty())
            warnings += "AI request failed: " + err + "\n";
    }

    reporter->write({result, levels, hours, top, diag, opt.from, opt.to}, out);
}
