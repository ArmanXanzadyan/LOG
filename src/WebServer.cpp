#include "WebServer.h"
#include <cstdlib>
#include <iostream>
#include <sstream>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
#define CLOSE_SOCKET closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
#define INVALID_SOCKET (-1)
#define CLOSE_SOCKET close
#endif

namespace
{
const char* kPage = R"PAGE(<!doctype html><html lang="hy"><head><meta charset="utf-8"><title>Log Analyzer</title><style>
:root{--fg:#e8e8ea;--bg:#15161a;--card:#1e2026;--line:#3a3d45;--acc:#4f7dff;--err:#ff8a80}
input,select{background:#15161a;color:var(--fg)}button{color:var(--fg)}.hint,h2,#status{color:#a0a3a8!important}
*{box-sizing:border-box}body{margin:0;font:14px/1.45 system-ui,"Segoe UI",sans-serif;background:var(--bg);color:var(--fg);display:flex;height:100vh}
aside{width:380px;flex:0 0 380px;padding:14px;background:var(--card);border-right:1px solid var(--line);overflow:auto;display:flex;flex-direction:column;gap:10px}
h1{font-size:1.2rem;margin:0}h2{font-size:.8rem;text-transform:uppercase;color:#666;margin:6px 0 2px}
input[type=text],select{width:100%;font:inherit;padding:5px 8px;border:1px solid var(--line);border-radius:6px}
button{font:inherit;border:1px solid var(--line);background:var(--card);padding:5px 10px;border-radius:6px;cursor:pointer}
button.on,button.pri{background:var(--acc);color:#fff;border-color:var(--acc)}
.row{display:flex;gap:6px;flex-wrap:wrap}
.drop{border:2px dashed var(--line);border-radius:8px;padding:14px;text-align:center;cursor:pointer}.drop.over{border-color:var(--acc)}
#status{font-size:.85rem;color:#666;white-space:pre-wrap}#status.err{color:var(--err)}
iframe{flex:1;border:0;background:var(--bg)}
.hint{font-size:.8rem;color:#666}
</style></head><body>
<aside>
 <h1>Log Analyzer</h1><div class="hint">GUI → C++ server (Parser, Filter, Counters, Diagnoser, Reporter)</div>
 <h2>1. Log ֆայլ</h2>
 <div class="drop" id="drop">Քաշիր ֆայլը կամ <u>սեղմիր</u><input type="file" id="file" hidden></div>
 <div id="fname" class="hint"></div>
 <select id="format"><option value="default">default ֆորմատ</option><option value="bracket">[bracket] ֆորմատ</option></select>
 <h2>2. Level</h2>
 <div class="row" id="levels"><button data-l="ERROR">ERROR</button><button data-l="WARNING">WARNING</button><button data-l="INFO">INFO</button><button data-l="DEBUG">DEBUG</button></div>
 <h2>3. grep / exclude (regex)</h2>
 <input type="text" id="grep" placeholder="օր.՝ connection"><input type="text" id="exclude" placeholder="չներառել">
 <h2>4. Ժամանակ</h2>
 <input type="text" id="from" placeholder="from 2026-11-17 10:00:00"><input type="text" id="to" placeholder="to 2026-11-17 10:59:59">
 <h2>5. AI</h2>
 <select id="ai"><option value="">Միայն ներկառուցված ախտորոշում</option><option value="gemini">Google Gemini (անվճար key)</option><option value="ollama">Ollama (local, առանց key)</option><option value="claude">Claude (Anthropic)</option></select>
 <input type="password" id="key" placeholder="API key (Gemini / Claude)">
 <div class="row"><button class="pri" id="go">Վերլուծել</button><button id="reset">Մաքրել</button></div>
 <h2>6. Պահել առանձին ֆայլում</h2>
 <div class="row"><button data-t="txt">.txt</button><button data-t="csv">.csv</button><button data-t="html">.html</button></div>
 <div id="status"></div>
</aside>
<iframe id="view" name="view" srcdoc="<body style='background:#15161a;color:#a0a3a8;font:18px system-ui;display:flex;align-items:center;justify-content:center;height:90vh;margin:0'>&#8592; Ընտրիր log ֆայլը ձախ կողմում, և այստեղ կհայտնվի վերլուծությունը</body>"></iframe>
<script>
let log='';const $=id=>document.getElementById(id),sel=new Set();
function status(t,err){$('status').textContent=t;$('status').className=err?'err':'';}
async function analyze(){
 if(!log){status('Նախ ընտրիր log ֆայլը',true);return;}
 const p=new URLSearchParams({log,format:$('format').value,levels:[...sel].join(','),grep:$('grep').value,
  exclude:$('exclude').value,from:$('from').value.trim(),to:$('to').value.trim(),ai:$('ai').value,key:$('key').value});
 status('Վերլուծում եմ…');
 const r=await fetch('/analyze',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:p});
 const t=await r.text();
 if(!r.ok){status(t,true);return;}
 status(t);$('view').removeAttribute('srcdoc');$('view').src='/report?'+Date.now();
}
function load(f){f.text().then(t=>{log=t;$('fname').textContent=f.name+' ('+t.split('\n').length+' տող)';analyze();});}
$('file').onchange=()=>$('file').files[0]&&load($('file').files[0]);
const d=$('drop');d.onclick=()=>$('file').click();
d.ondragover=e=>{e.preventDefault();d.classList.add('over');};d.ondragleave=()=>d.classList.remove('over');
d.ondrop=e=>{e.preventDefault();d.classList.remove('over');e.dataTransfer.files[0]&&load(e.dataTransfer.files[0]);};
$('levels').onclick=e=>{const b=e.target.closest('button');if(!b)return;sel.has(b.dataset.l)?sel.delete(b.dataset.l):sel.add(b.dataset.l);b.classList.toggle('on');analyze();};
$('format').onchange=analyze;$('ai').onchange=analyze;$('go').onclick=analyze;
['grep','exclude','from','to'].forEach(id=>$(id).onkeydown=e=>{if(e.key==='Enter')analyze();});
$('reset').onclick=()=>{sel.clear();document.querySelectorAll('#levels button').forEach(b=>b.classList.remove('on'));['grep','exclude','from','to'].forEach(id=>$(id).value='');analyze();};
document.querySelectorAll('[data-t]').forEach(b=>b.onclick=()=>{if(log)location.href='/download?type='+b.dataset.t;});
</script></body></html>)PAGE";

std::string response(const std::string& status, const std::string& type, const std::string& body,
                     const std::string& extraHeaders = "")
{
    std::ostringstream r;
    r << "HTTP/1.1 " << status << "\r\nContent-Type: " << type << "\r\nContent-Length: " << body.size()
      << "\r\nConnection: close\r\n" << extraHeaders << "\r\n" << body;
    return r.str();
}

void openBrowser(const std::string& url)
{
#ifdef _WIN32
    std::system(("start \"\" " + url).c_str());
#elif defined(__APPLE__)
    std::system(("open " + url).c_str());
#else
    std::system(("xdg-open " + url + " >/dev/null 2>&1 &").c_str());
#endif
}
}

std::string WebServer::urlDecode(const std::string& s)
{
    std::string r;
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] == '+')
            r += ' ';
        else if (s[i] == '%' && i + 2 < s.size())
        {
            r += static_cast<char>(std::stoi(s.substr(i + 1, 2), nullptr, 16));
            i += 2;
        }
        else
            r += s[i];
    }
    return r;
}

std::map<std::string, std::string> WebServer::parseForm(const std::string& body)
{
    std::map<std::string, std::string> r;
    std::stringstream ss(body);
    std::string pair;
    while (std::getline(ss, pair, '&'))
    {
        size_t eq = pair.find('=');
        if (eq != std::string::npos)
            r[urlDecode(pair.substr(0, eq))] = urlDecode(pair.substr(eq + 1));
    }
    return r;
}

std::string WebServer::analyze(const std::string& body)
{
    auto f = parseForm(body);
    Options opt;
    opt.format = f["format"].empty() ? "default" : f["format"];
    opt.levels = f["levels"];
    opt.grep = f["grep"];
    opt.exclude = f["exclude"];
    opt.from = f["from"];
    opt.to = f["to"];
    opt.ai = f["ai"];
    opt.aiKey = f["key"];
    opt.report = "html";

    try
    {
        std::istringstream in(f["log"]);
        std::ostringstream out;
        std::string warnings;
        runPipeline(opt, in, out, warnings);
        m_log = f["log"];
        m_options = opt;
        m_options.ai.clear();  // downloads must not call the AI again
        m_report = out.str();
        return response("200 OK", "text/plain; charset=utf-8", warnings.empty() ? "Պատրաստ է" : "Warning: " + warnings);
    }
    catch (const std::exception& ex)
    {
        return response("400 Bad Request", "text/plain; charset=utf-8", std::string("Սխալ՝ ") + ex.what());
    }
}

std::string WebServer::download(const std::string& type)
{
    Options opt = m_options;
    opt.report = type == "txt" ? "text" : type;
    try
    {
        std::istringstream in(m_log);
        std::ostringstream out;
        std::string warnings;
        runPipeline(opt, in, out, warnings);
        return response("200 OK", "application/octet-stream", out.str(),
                        "Content-Disposition: attachment; filename=\"result." + type + "\"\r\n");
    }
    catch (const std::exception& ex)
    {
        return response("400 Bad Request", "text/plain; charset=utf-8", ex.what());
    }
}

std::string WebServer::handle(const std::string& method, const std::string& target, const std::string& body)
{
    std::string path = target.substr(0, target.find('?'));
    if (method == "GET" && path == "/")
        return response("200 OK", "text/html; charset=utf-8", kPage);
    if (method == "POST" && path == "/analyze")
        return analyze(body);
    if (method == "GET" && path == "/report")
        return response("200 OK", "text/html; charset=utf-8", m_report);
    if (method == "GET" && path == "/download")
    {
        auto q = parseForm(target.find('?') == std::string::npos ? "" : target.substr(target.find('?') + 1));
        return download(q["type"]);
    }
    return response("404 Not Found", "text/plain", "Not found");
}

int WebServer::run()
{
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    socket_t server = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<unsigned short>(m_port));
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // only this computer can connect
    if (server == INVALID_SOCKET || bind(server, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 ||
        listen(server, 8) != 0)
    {
        std::cerr << "Error: cannot listen on port " << m_port << "\n";
        return 1;
    }

    std::string url = "http://127.0.0.1:" + std::to_string(m_port) + "/";
    std::cout << "GUI is running at " << url << "  (Ctrl+C to stop)\n";
    openBrowser(url);

    for (;;)
    {
        socket_t client = accept(server, nullptr, nullptr);
        if (client == INVALID_SOCKET)
            continue;

        // Read headers, then the body according to Content-Length.
        std::string req;
        char buf[8192];
        size_t headerEnd = std::string::npos, need = 0;
        for (;;)
        {
            int n = recv(client, buf, sizeof(buf), 0);
            if (n <= 0)
                break;
            req.append(buf, n);
            if (headerEnd == std::string::npos && (headerEnd = req.find("\r\n\r\n")) != std::string::npos)
            {
                size_t cl = req.find("Content-Length:");
                if (cl == std::string::npos)
                    cl = req.find("content-length:");
                need = (cl != std::string::npos && cl < headerEnd) ? std::stoul(req.substr(cl + 15)) : 0;
            }
            if (headerEnd != std::string::npos && req.size() >= headerEnd + 4 + need)
                break;
        }

        std::string reply = response("400 Bad Request", "text/plain", "Bad request");
        if (headerEnd != std::string::npos)
        {
            std::istringstream first(req.substr(0, req.find("\r\n")));
            std::string method, target;
            first >> method >> target;
            reply = handle(method, target, req.substr(headerEnd + 4, need));
        }
        for (size_t sent = 0; sent < reply.size();)
        {
            int n = send(client, reply.data() + sent, static_cast<int>(reply.size() - sent), 0);
            if (n <= 0)
                break;
            sent += n;
        }
        CLOSE_SOCKET(client);
    }
}
