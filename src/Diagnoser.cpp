#include "Diagnoser.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace
{
// Seconds since 1970 for "YYYY-MM-DD HH:MM:SS" (days_from_civil algorithm).
long long toSeconds(const std::string& ts)
{
    int y = std::stoi(ts.substr(0, 4)), m = std::stoi(ts.substr(5, 2)), d = std::stoi(ts.substr(8, 2));
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    long long yoe = y - era * 400;
    long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long long days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return days * 86400 + std::stoi(ts.substr(11, 2)) * 3600 + std::stoi(ts.substr(14, 2)) * 60 +
           std::stoi(ts.substr(17, 2));
}

bool isProblem(const LogEntry& e) { return e.level == "ERROR" || e.level == "WARNING"; }

std::string jsonEscape(const std::string& s)
{
    std::string r;
    for (unsigned char c : s)
    {
        if (c == '"') r += "\\\"";
        else if (c == '\\') r += "\\\\";
        else if (c == '\n') r += "\\n";
        else if (c < 0x20) r += ' ';
        else r += static_cast<char>(c);
    }
    return r;
}

void appendUtf8(std::string& out, unsigned cp)
{
    if (cp < 0x80) out += static_cast<char>(cp);
    else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    else { out += static_cast<char>(0xE0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
}

// Extracts the string value that follows `key` in a JSON text.
std::string jsonString(const std::string& json, const std::string& key)
{
    size_t p = json.find("\"" + key + "\"");
    if (p == std::string::npos) return "";
    p = json.find('"', json.find(':', p) + 1);
    std::string r;
    for (size_t i = p + 1; i < json.size() && json[i] != '"'; ++i)
    {
        if (json[i] != '\\') { r += json[i]; continue; }
        char c = json[++i];
        if (c == 'n') r += '\n';
        else if (c == 't') r += '\t';
        else if (c == 'u') { appendUtf8(r, std::stoul(json.substr(i + 1, 4), nullptr, 16)); i += 4; }
        else r += c;
    }
    return r;
}
}

Diagnoser::Diagnoser()
{
    auto add = [this](const char* re, const char* title, const char* cause, const char* advice, bool critical) {
        addRule(std::make_unique<RegexRule>(re, Finding{title, cause, advice, critical, {}}));
    };
    add(R"(connection\s*\S*\s*(lost|refused|reset|closed)|disconnect)", "Ցանցային կապի խնդիր",
        "Կապը սերվերի կամ բազայի հետ կրկնվող կերպով կորչում է՝ ցանցի անկայունություն, հեռավոր սերվերի ծանրաբեռնվածություն կամ փոքր timeout։",
        "Ստուգել ցանցը և հեռավոր սերվերը, ավելացնել retry/backoff և keep-alive։", true);
    add(R"(no space|disk (usage|full)|disk \d+% full|quota)", "Սկավառակը լցվում է",
        "Սկավառակի զբաղվածությունը աճում է, ինչը բերում է ֆայլ գրելու սխալների։",
        "Ազատել տեղ, միացնել log rotation, մոնիտորինգ 80%-ից բարձր։", true);
    add(R"(failed to (write|open|read)|permission denied|access denied|cannot open)", "Ֆայլային I/O սխալ",
        "Ծրագիրը չի կարողանում ֆայլ գրել/կարդալ՝ տեղի պակաս, իրավունքներ կամ սխալ ճանապարհ։",
        "Ստուգել ճանապարհը, իրավունքները և ազատ տեղը։", true);
    add(R"(out of memory|\boom\b|bad_alloc)", "Հիշողության պակաս", "Պրոցեսը սպառել է հիշողությունը։",
        "Ստուգել memory leak-երը, մեծացնել limit-ը։", true);
    add(R"(exception|segmentation|crash|core dumped)", "Ծրագրի վթար", "Կոդում չմշակված բացառիկ իրավիճակ։",
        "Նայել stack trace-ը, ավելացնել ստուգումներ։", true);
    add(R"(slow query|timeout|timed out)", "Դանդաղություն / timeout",
        "Հարցումները դանդաղ են կատարվում, ինչը հաճախ նախորդում է կապի կորստին։",
        "Ավելացնել index-ներ, ստուգել բազայի բեռնվածությունը։", false);
    add(R"(login failed|unauthori[sz]ed|forbidden|invalid (password|token))", "Նույնականացման խնդիր",
        "Մուտքի կամ token-ի սխալներ։", "Ստուգել credentials-ը և token-ի ժամկետը։", false);
}

Diagnosis Diagnoser::run(const std::vector<LogEntry>& entries) const
{
    Diagnosis d;
    for (const auto& rule : m_rules)
    {
        Finding f = rule->describe();
        for (const auto& e : entries)
            if (isProblem(e) && rule->matches(e))
                f.lines.push_back(e.lineNumber);
        if (!f.lines.empty())
            d.findings.push_back(std::move(f));
    }
    std::stable_sort(d.findings.begin(), d.findings.end(), [](const Finding& a, const Finding& b) {
        return a.critical != b.critical ? a.critical : a.lines.size() > b.lines.size();
    });

    std::vector<const LogEntry*> errors;
    for (const auto& e : entries)
        if (e.level == "ERROR")
            errors.push_back(&e);
    if (errors.empty())
        return d;

    // Warnings right before the first error usually show how the problem started.
    for (const auto& e : entries)
        if (e.level == "WARNING" && e.lineNumber < errors[0]->lineNumber)
            d.warningsBeforeFirstError.push_back(e.lineNumber);
    if (d.warningsBeforeFirstError.size() > 3)
        d.warningsBeforeFirstError.erase(d.warningsBeforeFirstError.begin(), d.warningsBeforeFirstError.end() - 3);

    for (size_t i = 0; i < errors.size(); ++i)
    {
        long long t0 = toSeconds(errors[i]->timestamp);
        size_t j = i;
        while (j + 1 < errors.size() && toSeconds(errors[j + 1]->timestamp) - t0 <= 600)
            ++j;
        if (static_cast<int>(j - i + 1) > d.burstCount)
        {
            d.burstCount = static_cast<int>(j - i + 1);
            d.burstFrom = errors[i]->timestamp;
            d.burstTo = errors[j]->timestamp;
        }
    }
    return d;
}

std::string askAI(const std::string& provider, const std::vector<LogEntry>& entries, const std::string& apiKey,
                  std::string& error)
{
    // Problem lines plus up to 3 lines of context before each.
    std::ostringstream excerpt;
    int sent = 0;
    for (size_t i = 0; i < entries.size() && sent < 300; ++i)
    {
        bool near = false;
        for (size_t k = i; k < entries.size() && k <= i + 3; ++k)
            near = near || isProblem(entries[k]);
        if (!near) continue;
        const auto& e = entries[i];
        excerpt << "line " << e.lineNumber << ": " << e.timestamp << " " << e.level << " " << e.message << "\n";
        ++sent;
    }
    std::string prompt =
        "You are a log analysis engineer. Below is a log excerpt (line number: line). Answer in Armenian, briefly: "
        "1) the most probable root cause, 2) the chain of events with line numbers written as 'line N', 3) what to do.\n\n" +
        excerpt.str();

    const std::string body = "ai_request.json", headers = "ai_headers.txt", reply = "ai_reply.json";
    // Each provider: its request JSON, its HTTP headers, its URL and the JSON field holding the answer.
    std::string url, answerField = "text";
    std::ofstream h(headers);
    std::ofstream b(body);
    h << "content-type: application/json\n";
    if (provider == "claude")
    {
        b << R"({"model":"claude-sonnet-5-5","max_tokens":1200,"messages":[{"role":"user","content":")" << jsonEscape(prompt) << "\"}]}";
        h << "x-api-key: " << apiKey << "\nanthropic-version: 2023-06-01\n";
        url = "https://api.anthropic.com/v1/messages";
    }
    else if (provider == "gemini")
    {
        b << R"({"contents":[{"parts":[{"text":")" << jsonEscape(prompt) << "\"}]}]}";
        h << "x-goog-api-key: " << apiKey << "\n";
        const char* model = std::getenv("GEMINI_MODEL");
        url = std::string("https://generativelanguage.googleapis.com/v1beta/models/") +
              (model ? model : "gemini-3.5-flash-lite") + ":generateContent";
    }
    else if (provider == "ollama")  // free local model, no key: https://ollama.com, "ollama pull llama3.2"
    {
        const char* model = std::getenv("OLLAMA_MODEL");
        b << R"({"model":")" << (model ? model : "llama3.2") << R"(","stream":false,"prompt":")" << jsonEscape(prompt) << "\"}";
        url = "http://127.0.0.1:11434/api/generate";
        answerField = "response";
    }
    else
    {
        error = "unknown AI provider " + provider;
        return "";
    }
    h.close();
    b.close();
    std::string cmd = "curl -s -o " + reply + " -H @" + headers + " --data-binary @" + body + " \"" + url + "\"";
    int rc = std::system(cmd.c_str());
    std::remove(headers.c_str());
    std::remove(body.c_str());

    std::ifstream in(reply);
    std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    std::remove(reply.c_str());
    if (rc != 0 || json.empty())
    {
        error = "curl failed (is curl installed and the network available?)";
        return "";
    }
    if (json.find("\"error\"") != std::string::npos)
    {
        error = jsonString(json, "message");
        if (error.empty())
            error = jsonString(json, "error");
        return "";
    }
    std::string answer = jsonString(json, answerField);
    if (answer.empty())
        error = "empty answer: " + json.substr(0, 200);
    return answer;
}
