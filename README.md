# Log Analyzer (C++17)

Կուրսային աշխատանք «Ծրագրավորման տեխնոլոգիաներ» — թեմա №28՝ log ֆայլերի վերլուծիչ.

Ծրագիրը կարդում է log ֆայլ, ֆիլտրում է ըստ մակարդակի / regex-ի / ժամանակի, հաշվում վիճակագրություն
և արդյունքը տալիս text, CSV կամ HTML տեսքով։

Կուրսային աշխատանքը՝ [docs/Kursayin_LogAnalyzer_Arman_Xanzadyan.docx](docs/Kursayin_LogAnalyzer_Arman_Xanzadyan.docx), ներկայացումը՝ [docs/Presentation_LogAnalyzer_Arman_Xanzadyan.pdf](docs/Presentation_LogAnalyzer_Arman_Xanzadyan.pdf).

Մանրամասն նկարագրությունը և կիրառված design pattern-ները՝ [docs/index.html](docs/index.html).

## Build

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Linux / MinGW:

```
cmake -S . -B build && cmake --build build
```

## Run

```
build/Release/log_tests.exe
build/Release/log_analyzer.exe samples/sample.log --level ERROR,WARN --from "2026-11-17 10:00:00"
build/Release/log_analyzer.exe samples/sample.log --grep "connection" --report html --out report.html
```

| Option | Meaning |
|---|---|
| `--format default\|bracket` | log line format |
| `--level ERROR,WARNING` | keep only these levels |
| `--grep <regex>` | keep messages matching regex |
| `--exclude <regex>` | drop messages matching regex |
| `--from`, `--to` | time range `"YYYY-MM-DD HH:MM:SS"` (inclusive) |
| `--report text\|csv\|html` | output type |
| `--out <file>` | write to file |
| `--ai claude\|gemini\|ollama` | also ask an AI model for the root cause via `curl`. Keys: `ANTHROPIC_API_KEY`, `GEMINI_API_KEY` (free at aistudio.google.com); Ollama runs locally without a key |

## Graphical interface

```
build/Release/log_analyzer.exe --gui        # opens http://127.0.0.1:8080 in the browser
```

The C++ program starts a small local web server (WebServer.cpp, loopback only). The page is a thin client:
choose a log file, click ERROR/WARNING/..., type grep/exclude/time range, and the C++ pipeline
(Parser -> Filter -> Counters -> Diagnoser -> Reporter) produces the report shown on the right.
Results can be saved as .txt / .csv / .html.

## HTML report

`--report html` creates an interactive page: numbered full log, results that link to their line, level buttons,
time range (`--from/--to`) highlighted in the log, hourly chart, and an automatic diagnosis (probable root cause,
warnings before the first error, error peak). Diagnosis is also printed in the text report.

## Design patterns

Strategy, Composite, Decorator, Factory, Observer, Template Method, Facade — տես `docs/index.html`.
