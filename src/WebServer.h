#pragma once
#include "Pipeline.h"
#include <map>
#include <string>

// Minimal local HTTP server: the browser is only the screen, all analysis runs in runPipeline().
//   GET  /                 GUI page
//   POST /analyze          form fields (log text + options), runs the analysis
//   GET  /report           last HTML report (shown in the page's frame)
//   GET  /download?type=X  last analysis as txt / csv / html file
class WebServer
{
public:
    explicit WebServer(int port) : m_port(port) {}
    int run();  // blocks until the process is stopped

    // Public for unit tests.
    static std::map<std::string, std::string> parseForm(const std::string& body);
    static std::string urlDecode(const std::string& s);

private:
    std::string handle(const std::string& method, const std::string& target, const std::string& body);
    std::string analyze(const std::string& body);
    std::string download(const std::string& type);

    int m_port;
    std::string m_log;      // text of the last uploaded log
    Options m_options;      // options of the last analysis
    std::string m_report;   // last HTML report
};
