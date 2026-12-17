from pathlib import Path

def replace_once(path, old, new):
    text = path.read_text()
    if new in text:
        return
    if text.count(old) != 1:
        raise SystemExit(f"Unexpected source contents in {path}: {old!r}")
    path.write_text(text.replace(old, new, 1))

base = Path("third_party/gapbs/src")
cli = base / "command_line.h"
bfs = base / "bfs.cc"

replace_once(cli,
    "  bool enable_logging_ = false;\n",
    "  bool enable_logging_ = false;\n  int alpha_ = 15;\n  int beta_ = 18;\n")

replace_once(cli,
    '    get_args_ += "an:r:vl";\n',
    '    get_args_ += "an:r:vlA:B:";\n')

replace_once(cli,
    '    AddHelpLine(\'l\', "", "log performance within each trial", "false");\n',
    '    AddHelpLine(\'l\', "", "log performance within each trial", "false");\n'
    '    AddHelpLine(\'A\', "alpha", "direction-optimizing BFS alpha", "15");\n'
    '    AddHelpLine(\'B\', "beta", "direction-optimizing BFS beta", "18");\n')

replace_once(cli,
    "      case 'l': enable_logging_ = true;                 break;\n",
    "      case 'l': enable_logging_ = true;                 break;\n"
    "      case 'A': alpha_ = atoi(opt_arg);                 break;\n"
    "      case 'B': beta_ = atoi(opt_arg);                  break;\n")

replace_once(cli,
    "  bool logging_en() const { return enable_logging_; }\n",
    "  bool logging_en() const { return enable_logging_; }\n"
    "  int alpha() const { return alpha_; }\n"
    "  int beta() const { return beta_; }\n")

replace_once(bfs,
    "return DOBFS(g, sp.PickNext(), cli.logging_en());",
    "return DOBFS(g, sp.PickNext(), cli.logging_en(), cli.alpha(), cli.beta());")

print("GAPBS alpha/beta patch applied.")
