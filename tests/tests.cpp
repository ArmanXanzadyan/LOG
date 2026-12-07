#include "Analyzer.h"
#include "Diagnoser.h"
#include "Reporter.h"
#include "WebServer.h"
#include <iostream>
#include <sstream>

static int g_failed = 0;
#define CHECK(cond)                                                                       \
    do                                                                                    \
    {                                                                                     \
        if (!(cond))                                                                      \
        {                                                                                 \
            std::cerr << "FAILED: " #cond " (" << __FILE__ << ":" << __LINE__ << ")\n"; \
            ++g_failed;                                                                   \
        }                                                                                 \
    } while (0)

static const char* kLog =
    "2026-11-17 09:15:00 INFO Server started\n"
    "2026-11-17 10:00:01.250 ERROR Connection 17 lost\n"
    "garbage line\n"
    "2026-11-17T10:30:00 WARN Disk 80% full\n"
    "2026-11-17 11:00:00 [ERROR] Connection 42 lost\n";

static void testParser()
{
    auto p = ParserFactory::create("default");
    auto e = p->parse("2026-11-17T10:30:00 WARN Disk full", 1);
    CHECK(e.has_value());
    CHECK(e->timestamp == "2026-11-17 10:30:00");
    CHECK(e->level == "WARNING");
    CHECK(e->hour() == 10);
    CHECK(!p->parse("not a log line", 2));

    auto b = ParserFactory::create("bracket");
    CHECK(b->parse("[2026-11-17 10:30:00] ERROR: boom", 1)->message == "boom");
}

static void testFilters()
{
    LogEntry e{"2026-11-17 10:00:00", "ERROR", "Connection lost", 1};
    CHECK(LevelFilter({"ERROR"}).accept(e));
    CHECK(!LevelFilter({"INFO"}).accept(e));
    CHECK(RegexFilter("conn.*lost").accept(e));
    CHECK(TimeRangeFilter("2026-11-17 09:00:00", "").accept(e));
    CHECK(!TimeRangeFilter("", "2026-11-17 09:00:00").accept(e));
    CHECK(!NotFilter(std::make_unique<RegexFilter>("lost")).accept(e));
}

static void testAnalyzer()
{
    auto f = std::make_unique<AndFilter>();
    f->add(std::make_unique<LevelFilter>(std::set<std::string>{"ERROR"}));
    Analyzer a(ParserFactory::create("default"), std::move(f));
    LevelCounter levels;
    HourlyCounter hours;
    TopMessages top;
    a.subscribe(&levels);
    a.subscribe(&hours);
    a.subscribe(&top);

    std::istringstream in(kLog);
    auto r = a.run(in);
    CHECK(r.totalLines == 5);
    CHECK(r.parsedLines == 4);
    CHECK(r.matches.size() == 2);
    CHECK(levels.counts().at("ERROR") == 2);
    CHECK(hours.counts().at(10) == 1);
    CHECK(top.top(1)[0].first == "Connection # lost");
    CHECK(top.top(1)[0].second == 2);

    std::ostringstream csv;
    Diagnosis diag = Diagnoser().run(r.allEntries);
    ReporterFactory::create("csv")->write({r, levels, hours, top, diag, "", ""}, csv);
    CHECK(csv.str().rfind("line,timestamp,level,message\n", 0) == 0);

    CHECK(r.rawLines.size() == 5);
    CHECK(r.allEntries.size() == 4);
    std::ostringstream html;
    ReporterFactory::create("html")->write({r, levels, hours, top, diag, "2026-11-17 10:00:00", "2026-11-17 10:59:59"}, html);
    CHECK(html.str().find("id=\"L3\"") != std::string::npos);        // every line is numbered
    CHECK(html.str().find("href=\"#L2\"") != std::string::npos);     // results link to lines
    CHECK(html.str().find("ln WARNING range") != std::string::npos);  // line 4 is inside the range
}

static void testDiagnoser()
{
    std::vector<LogEntry> v = {
        {"2026-11-17 09:00:00", "WARNING", "Slow query: 1500 ms", 1},
        {"2026-11-17 10:00:00", "ERROR", "Connection 17 lost", 2},
        {"2026-11-17 10:05:00", "ERROR", "Connection 17 lost", 3},
        {"2026-11-17 12:00:00", "ERROR", "Failed to write file x", 4},
        {"2026-11-17 12:01:00", "INFO", "Connection 5 lost", 5},  // INFO is not a problem
    };
    Diagnosis d = Diagnoser().run(v);
    CHECK(d.findings.size() == 3);
    CHECK(d.findings[0].title == "Ցանցային կապի խնդիր");
    CHECK(d.findings[0].lines == std::vector<int>({2, 3}));
    CHECK(!d.findings.back().critical);
    CHECK(d.warningsBeforeFirstError == std::vector<int>({1}));
    CHECK(d.burstCount == 2);
    CHECK(d.burstTo == "2026-11-17 10:05:00");
    CHECK(Diagnoser().run({}).findings.empty());
}

static void testGui()
{
    CHECK(WebServer::urlDecode("a+b%3D%25") == "a b=%");
    auto f = WebServer::parseForm("levels=ERROR%2CWARNING&grep=conn&log=x%0Ay");
    CHECK(f["levels"] == "ERROR,WARNING");
    CHECK(f["log"] == "x\ny");

    Options opt;
    opt.levels = "ERROR";
    opt.grep = "connection";
    std::istringstream in(kLog);
    std::ostringstream out;
    std::string warnings;
    runPipeline(opt, in, out, warnings);
    CHECK(out.str().rfind("2: ", 0) == 0);  // text report starts with the numbered line 2
    CHECK(warnings.empty());
}

int main()
{
    testParser();
    testFilters();
    testAnalyzer();
    testDiagnoser();
    testGui();
    std::cout << (g_failed ? "SOME TESTS FAILED\n" : "All tests passed\n");
    return g_failed ? 1 : 0;
}
