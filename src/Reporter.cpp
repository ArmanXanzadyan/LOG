#include "Reporter.h"
#include <algorithm>
#include <map>
#include <regex>
#include <set>
#include <stdexcept>

namespace
{
std::string csvEscape(const std::string& s)
{
    std::string r = "\"";
    for (char c : s)
        r += (c == '"') ? std::string("\"\"") : std::string(1, c);
    return r + "\"";
}

std::string htmlEscape(const std::string& s)
{
    std::string r;
    for (char c : s)
    {
        switch (c)
        {
        case '<': r += "&lt;"; break;
        case '>': r += "&gt;"; break;
        case '&': r += "&amp;"; break;
        case '"': r += "&quot;"; break;
        default: r += c;
        }
    }
    return r;
}

std::string joinLines(const std::vector<int>& lines)
{
    std::string r;
    for (int n : lines)
        r += (r.empty() ? "" : ", ") + std::to_string(n);
    return r;
}

std::string lineLinks(const std::vector<int>& lines)
{
    std::string r;
    for (int n : lines)
        r += (r.empty() ? "" : ", ") + ("<a href=\"#L" + std::to_string(n) + "\">" + std::to_string(n) + "</a>");
    return r;
}

// Turns "line 12" / "տող 12" in the AI answer into links.
std::string linkify(const std::string& s)
{
    static const std::regex re(R"((line|lines|տող|տողեր)\s+(\d+))", std::regex::icase);
    return std::regex_replace(s, re, "<a href=\"#L$2\">$1 $2</a>");
}
}

void TextReporter::entries(const ReportData& d, std::ostream& out) const
{
    for (const auto& e : d.result.matches)
        out << e.lineNumber << ": " << e.timestamp << " " << e.level << " " << e.message << "\n";
}

void TextReporter::summary(const ReportData& d, std::ostream& out) const
{
    out << "\n=== Summary ===\n";
    out << "Lines: " << d.result.totalLines << ", parsed: " << d.result.parsedLines
        << ", matched: " << d.result.matches.size() << "\n";
    out << "By level:\n";
    for (const auto& [level, n] : d.levels.counts())
        out << "  " << level << ": " << n << "\n";
    out << "By hour:\n";
    for (const auto& [hour, n] : d.hours.counts())
        out << "  " << (hour < 10 ? "0" : "") << hour << ":00  " << std::string(n, '#') << " " << n << "\n";
    out << "Top messages:\n";
    for (const auto& [msg, n] : d.top.top(5))
        out << "  " << n << " x " << msg << "\n";

    out << "\n=== Diagnosis ===\n";
    if (d.diag.findings.empty())
        out << "No known problems found.\n";
    for (size_t i = 0; i < d.diag.findings.size(); ++i)
    {
        const auto& f = d.diag.findings[i];
        out << (i == 0 ? "* Most probable cause: " : "* ") << f.title << " (lines " << joinLines(f.lines) << ")\n"
            << "  " << f.cause << "\n  Advice: " << f.advice << "\n";
    }
    if (!d.diag.warningsBeforeFirstError.empty())
        out << "Warnings before the first error: lines " << joinLines(d.diag.warningsBeforeFirstError) << "\n";
    if (d.diag.burstCount >= 2)
        out << "Peak: " << d.diag.burstCount << " errors in 10 min, " << d.diag.burstFrom << " -> " << d.diag.burstTo << "\n";
    if (!d.diag.aiText.empty())
        out << "\n=== AI answer ===\n" << d.diag.aiText << "\n";
}

void CsvReporter::header(const ReportData&, std::ostream& out) const
{
    out << "line,timestamp,level,message\n";
}

void CsvReporter::entries(const ReportData& d, std::ostream& out) const
{
    for (const auto& e : d.result.matches)
        out << e.lineNumber << "," << e.timestamp << "," << e.level << "," << csvEscape(e.message) << "\n";
}

void HtmlReporter::header(const ReportData& d, std::ostream& out) const
{
    out << R"(<!doctype html><html lang="hy"><head><meta charset="utf-8"><title>Log report</title><style>
:root{--fg:#e8e8ea;--bg:#15161a;--card:#1e2026;--line:#3a3d45;--acc:#7aa2ff;--err:#ff8a80;--errs:#3a1f22;--warn:#ffb74d;--warns:#3a2e17;--range:#1c3050;--hl:#5c5200}
*{box-sizing:border-box}body{margin:0;font:14px/1.45 system-ui,"Segoe UI",sans-serif;background:var(--bg);color:var(--fg)}
header{padding:10px 16px;background:var(--card);border-bottom:1px solid var(--line)}h1{margin:0;font-size:1.2rem}
.wrap{display:grid;grid-template-columns:minmax(340px,40%) 1fr;gap:12px;padding:12px;height:calc(100vh - 50px)}
.col{overflow:auto;display:flex;flex-direction:column;gap:10px}
.card{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:10px}
h2{font-size:.85rem;text-transform:uppercase;color:#a0a3a8;margin:0 0 6px}
.mono,.log{font:12.5px/1.45 Consolas,ui-monospace,monospace}
a{color:var(--acc);text-decoration:none}a:hover{text-decoration:underline}
.res a{display:block;color:var(--fg)}.res a:hover{background:#2a3350}.res b{color:var(--acc)}
.log{background:var(--card);border:1px solid var(--line);border-radius:8px;overflow:auto;flex:1}
.ln{display:flex;white-space:pre-wrap;word-break:break-word;padding:0 6px}.ln .n{flex:0 0 48px;color:#888;text-align:right;padding-right:10px}
.ln.ERROR{background:var(--errs)}.ln.WARNING{background:var(--warns)}.ln.match{font-weight:600}
.ln.range{background:var(--range);box-shadow:inset 4px 0 0 var(--acc)}.ln:target{background:var(--hl);outline:1px solid var(--acc)}
.ERROR .lv{color:var(--err)}.WARNING .lv{color:var(--warn)}
.btn{display:inline-block;border:1px solid var(--line);border-radius:6px;padding:3px 10px;margin:2px;cursor:pointer;background:var(--card)}.btn.on{background:var(--acc);color:#fff}
.bars{display:flex;align-items:flex-end;gap:4px;height:80px}.bars a{flex:1;background:var(--acc);opacity:.7;min-width:10px}
.hours{display:flex;gap:4px;font-size:11px;color:#a0a3a8}.hours span{flex:1;text-align:center;min-width:10px}
.cause{border-left:4px solid var(--err);background:var(--errs);padding:4px 8px;margin:6px 0;border-radius:4px}.cause.w{border-color:var(--warn);background:var(--warns)}
.banner{background:var(--range);border-left:4px solid var(--acc);padding:6px 10px;border-radius:6px}
</style></head><body><header><h1>Log report</h1></header><div class="wrap"><div class="col">
)";
    if (!d.from.empty() || !d.to.empty())
        out << "<div class=\"banner\">Ժամանակային միջակայք՝ <b>" << htmlEscape(d.from.empty() ? "սկիզբ" : d.from)
            << "</b> → <b>" << htmlEscape(d.to.empty() ? "վերջ" : d.to) << "</b> (ամբողջ log-ում ներկված է կապույտով)</div>\n";
}

void HtmlReporter::entries(const ReportData& d, std::ostream& out) const
{
    out << "<div class=\"card\"><h2>Արդյունք (" << d.result.matches.size() << " տող)</h2><div>";
    for (const char* lv : {"ERROR", "WARNING", "INFO", "DEBUG"})
        out << "<span class=\"btn\" data-l=\"" << lv << "\">" << lv << "</span>";
    out << "</div><div class=\"res mono\">\n";
    for (const auto& e : d.result.matches)
        out << "<a href=\"#L" << e.lineNumber << "\" class=\"" << e.level << "\"><b>" << e.lineNumber << "</b>  "
            << e.timestamp.substr(11) << " <span class=\"lv\">" << e.level << "</span> " << htmlEscape(e.message) << "</a>\n";
    out << "</div></div>\n";
}

void HtmlReporter::summary(const ReportData& d, std::ostream& out) const
{
    out << "<div class=\"card\"><h2>Հաշվիչներ</h2><p>Տողեր՝ " << d.result.totalLines << ", ճանաչված՝ "
        << d.result.parsedLines << ", ընտրված՝ " << d.result.matches.size() << "</p><p>";
    for (const auto& [level, n] : d.levels.counts())
        out << "<span class=\"" << level << "\"><b class=\"lv\">" << level << "</b>: " << n << "</span> &nbsp; ";
    out << "</p><div class=\"bars\">";
    int maxN = 1;
    for (const auto& [hour, n] : d.hours.counts())
        maxN = std::max(maxN, n);
    for (const auto& [hour, n] : d.hours.counts())
    {
        int first = 0;
        for (const auto& e : d.result.matches)
            if (e.hour() == hour)
            {
                first = e.lineNumber;
                break;
            }
        out << "<a href=\"#L" << first << "\" title=\"" << hour << ":00 - " << n << "\" style=\"height:" << n * 78 / maxN
            << "px\"></a>";
    }
    out << "</div><div class=\"hours\">";
    for (const auto& [hour, n] : d.hours.counts())
        out << "<span>" << hour << "</span>";
    out << "</div><p><b>Top հաղորդագրություններ</b></p><ol class=\"mono\">";
    for (const auto& [msg, n] : d.top.top(5))
        out << "<li>" << htmlEscape(msg) << " — " << n << "</li>";
    out << "</ol></div>\n";

    out << "<div class=\"card\"><h2>AI ախտորոշում</h2>";
    if (d.diag.findings.empty())
        out << "<p>Հայտնի խնդիրներ չեն գտնվել։</p>";
    for (size_t i = 0; i < d.diag.findings.size(); ++i)
    {
        const auto& f = d.diag.findings[i];
        out << "<div class=\"cause" << (f.critical ? "" : " w") << "\"><b>" << (i == 0 ? "Հիմնական հավանական պատճառ՝ " : "")
            << f.title << "</b> (" << f.lines.size() << " անգամ՝ " << lineLinks(f.lines) << ")<br>" << f.cause
            << "<br><i>Առաջարկ՝</i> " << f.advice << "</div>";
    }
    if (!d.diag.warningsBeforeFirstError.empty())
        out << "<p>Շղթա. առաջին error-ից առաջ եղել են warning-ներ՝ " << lineLinks(d.diag.warningsBeforeFirstError)
            << " → հավանաբար դրանք են բերել խնդրին։</p>";
    if (d.diag.burstCount >= 2)
        out << "<p>Պիկ. " << d.diag.burstCount << " error 10 րոպեում՝ " << d.diag.burstFrom.substr(11) << " → "
            << d.diag.burstTo.substr(11) << "</p>";
    if (!d.diag.aiText.empty())
        out << "<h2>AI պատասխան</h2><div style=\"white-space:pre-wrap\">" << linkify(htmlEscape(d.diag.aiText)) << "</div>";
    out << "</div></div>\n";

    // Right column: the whole log with numbered lines.
    std::set<int> matched;
    for (const auto& e : d.result.matches)
        matched.insert(e.lineNumber);
    std::map<int, const LogEntry*> parsed;
    for (const auto& e : d.result.allEntries)
        parsed[e.lineNumber] = &e;
    const bool hasRange = !d.from.empty() || !d.to.empty();
    out << "<div class=\"col\"><div class=\"log\">\n";
    for (size_t i = 0; i < d.result.rawLines.size(); ++i)
    {
        int n = static_cast<int>(i + 1);
        std::string cls = "ln";
        auto it = parsed.find(n);
        if (it != parsed.end())
        {
            const LogEntry& e = *it->second;
            cls += " " + e.level;
            if (matched.count(n))
                cls += " match";
            if (hasRange && (d.from.empty() || e.timestamp >= d.from) && (d.to.empty() || e.timestamp <= d.to))
                cls += " range";
        }
        out << "<div class=\"" << cls << "\" id=\"L" << n << "\"><a class=\"n\" href=\"#L" << n << "\">" << n
            << "</a><span>" << htmlEscape(d.result.rawLines[i]) << "</span></div>\n";
    }
    out << "</div></div>\n";
}

void HtmlReporter::footer(std::ostream& out) const
{
    // Level buttons: show only the chosen levels in the result list.
    out << R"(</div><script>
const on=new Set();document.querySelectorAll('.btn').forEach(b=>b.onclick=()=>{
 on.has(b.dataset.l)?on.delete(b.dataset.l):on.add(b.dataset.l);b.classList.toggle('on');
 document.querySelectorAll('.res a').forEach(a=>a.style.display=!on.size||on.has(a.className)?'':'none');});
</script></body></html>
)";
}

std::unique_ptr<Reporter> ReporterFactory::create(const std::string& name)
{
    if (name == "text")
        return std::make_unique<TextReporter>();
    if (name == "csv")
        return std::make_unique<CsvReporter>();
    if (name == "html")
        return std::make_unique<HtmlReporter>();
    throw std::invalid_argument("Unknown report type: " + name);
}
