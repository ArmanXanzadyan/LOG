#pragma once
#include "LogEntry.h"
#include <memory>
#include <regex>
#include <string>
#include <vector>

// One detected problem with the lines that prove it.
struct Finding
{
    std::string title;
    std::string cause;
    std::string advice;
    bool critical = true;
    std::vector<int> lines;
};

struct Diagnosis
{
    std::vector<Finding> findings;  // sorted: most probable cause first
    std::vector<int> warningsBeforeFirstError;
    int burstCount = 0;             // max errors in a 10-minute window
    std::string burstFrom, burstTo;
    std::string aiText;             // answer of the external AI model, if requested
};

// Strategy: one diagnostic rule.
class IRule
{
public:
    virtual ~IRule() = default;
    virtual bool matches(const LogEntry& e) const = 0;
    virtual Finding describe() const = 0;
};

class RegexRule : public IRule
{
public:
    RegexRule(const std::string& pattern, Finding info)
        : m_regex(pattern, std::regex::ECMAScript | std::regex::icase), m_info(std::move(info)) {}
    bool matches(const LogEntry& e) const override { return std::regex_search(e.message, m_regex); }
    Finding describe() const override { return m_info; }

private:
    std::regex m_regex;
    Finding m_info;
};

// Rule-based "AI": finds the probable root cause of the problems in a log.
class Diagnoser
{
public:
    Diagnoser();  // loads the built-in rules
    void addRule(std::unique_ptr<IRule> rule) { m_rules.push_back(std::move(rule)); }
    Diagnosis run(const std::vector<LogEntry>& entries) const;

private:
    std::vector<std::unique_ptr<IRule>> m_rules;
};

// Asks an AI model (via the curl tool) for the root cause. provider = claude | gemini | ollama.
// Returns "" and sets error on failure.
std::string askAI(const std::string& provider, const std::vector<LogEntry>& entries, const std::string& apiKey,
                  std::string& error);
