#!/usr/bin/env python3
"""Build doc/Project_Report.pdf from the three report sections.

The shared parts (introduction, architecture, conclusion) are in
doc/report/shared.md. The member sections doc/section_s1.md, section_s2.md
and section_s3.md are split at their headings and placed into the report
structure of Section 9 of the assignment. Member names come from the table
at the top of README.md, so the report follows any change made there.

Usage:  python3 doc/report/build_report.py
Output: Project_Report.html in the temporary directory, and
        doc/Project_Report.pdf if
        Chrome or Chromium is found (otherwise print the HTML to PDF from a
        browser). Only the Python standard library is used.
"""
import html
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

DOC = Path(__file__).resolve().parent.parent
ROOT = DOC.parent
OUT_HTML = Path(tempfile.gettempdir()) / "Project_Report.html"
OUT_PDF = DOC / "Project_Report.pdf"


# ---------------------------------------------------------------- reading

def read(path):
    return path.read_text(encoding="utf-8")


def split_sections(text, level):
    """Return {heading text: body} for headings of the given level."""
    marker = "#" * level + " "
    parts, title, body = {}, None, []
    for line in text.splitlines():
        if line.startswith(marker):
            if title is not None:
                parts[title] = "\n".join(body).strip("\n")
            title, body = line[len(marker):].strip(), []
        elif title is not None:
            body.append(line)
    if title is not None:
        parts[title] = "\n".join(body).strip("\n")
    return parts


def section(parts, prefix):
    """Body of the first section whose heading starts with prefix."""
    for title, body in parts.items():
        if title.startswith(prefix):
            return body
    sys.exit(f"build_report: no section starting with '{prefix}'")


def shared_parts(text):
    parts = {}
    for m in re.finditer(r"<!-- part: (\w+) -->\n(.*?)(?=<!-- part:|\Z)", text, re.S):
        parts[m.group(1)] = m.group(2).strip("\n")
    return parts


def demote(text, levels=1):
    """Move every heading down by the given number of levels."""
    return re.sub(r"^(#+) ", lambda m: "#" * (len(m.group(1)) + levels) + " ",
                  text, flags=re.M)


def members():
    rows = re.findall(r"^\| *(.+?) *\| *Student (\d)", read(ROOT / "README.md"), re.M)
    names = {f"S{n}": name for name, n in rows}
    for key in ("S1", "S2", "S3"):
        names.setdefault(key, "[Name (number)]")
    return names


# ---------------------------------------------------------------- assembly

def assemble():
    names = members()
    shared = shared_parts(read(DOC / "report" / "shared.md"))
    s1 = split_sections(read(DOC / "section_s1.md"), 2)
    s2 = split_sections(read(DOC / "section_s2.md"), 2)
    s3 = split_sections(read(DOC / "section_s3.md"), 2)

    # Student 3 keeps the experimental setup inside the benchmark design section.
    s3_design, _, s3_setup = section(s3, "2.").partition("### Experimental Setup")
    s3_setup = s3_setup.split("\n", 1)[1] if "\n" in s3_setup else s3_setup

    def sub(number, title, body):
        return f"### {number} {title}\n\n{demote(body, 1).strip()}\n"

    out = [shared["intro"], ""]
    out += [shared["background"], "",
            sub("2.1", "Processes and descriptors (Student 1)", section(s1, "2.")),
            sub("2.2", "Directories, inodes and links (Student 2)", section(s2, "2.")),
            sub("2.3", "File, link and permission operations (Student 3)", section(s3, "1."))]
    arch = shared["architecture"]
    for key, name in names.items():
        arch = arch.replace("{" + key + "}", name)
    out += [arch, ""]
    out += [shared["design"], "",
            sub("4.1", "Mini-shell and redirection", section(s1, "4.")),
            sub("4.2", "Directory traversal and inode tracking", section(s2, "4.")),
            sub("4.3", "Copy benchmark", s3_design)]
    out += [shared["method"], "",
            sub("5.1", "E1: redirection order (RQ1, H4)", section(s1, "5.")),
            sub("5.2", "E2 and E3: traversal and inode tracking (RQ2, RQ3, H3)", section(s2, "5.")),
            sub("5.3", "E4: copy performance (RQ4, H1, H2)", s3_setup)]
    out += [shared["results"], "",
            sub("6.1", "E1: redirection order", section(s1, "6.")),
            sub("6.2", "E2 and E3: traversal and inode tracking", section(s2, "6.")),
            sub("6.3", "E4: copy performance", section(s3, "3."))]
    out += [shared["discussion"], "",
            sub("7.1", "Redirection order (RQ1, H4)", section(s1, "7.")),
            sub("7.2", "Traversal and inode tracking (RQ2, RQ3, H3)", section(s2, "7.")),
            sub("7.3", "Copy performance (RQ4, H1, H2)", section(s3, "4."))]
    out += [shared["limitations"], "",
            "**Mini-shell.**", "", section(s1, "Limitations"), "",
            "**Directory analysis.**", "", section(s2, "Limitations"), "",
            "The limitations of the benchmark are discussed at the end of Section 7.3.", ""]
    out += [shared["conclusion"]]
    return "\n".join(out), names


# ---------------------------------------------------------------- markdown

def inline(text):
    """Convert inline markdown of one paragraph to HTML."""
    codes = []

    def keep_code(m):
        codes.append("<code>" + html.escape(m.group(1), quote=False) + "</code>")
        return f"\x00{len(codes) - 1}\x00"

    text = re.sub(r"`([^`]+)`", keep_code, text)
    text = re.sub(r"\$([^$]+)\$", lambda m: latex(m.group(1)), text)
    text = html.escape(text, quote=False)
    text = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", text)
    text = re.sub(r"(?<![\w*])\*(?!\s)(.+?)(?<!\s)\*(?![\w*])", r"<em>\1</em>", text)
    text = text.replace("  \n", "<br>").replace("\n", " ")
    return re.sub(r"\x00(\d+)\x00", lambda m: codes[int(m.group(1))], text)


def latex(expr):
    """The few LaTeX commands used in the sections, as plain text."""
    expr = re.sub(r"\\frac\{(.+?)\}\{(.+?)\}", r"(\1) / (\2)", expr)
    expr = re.sub(r"\\text\{(.+?)\}", r"\1", expr)
    return expr.replace("\\approx", "≈").replace("\\times", "×")


def table(lines):
    rows = [[c.strip() for c in l.strip().strip("|").split("|")] for l in lines]
    aligns = []
    for cell in rows[1]:
        aligns.append("right" if cell.endswith(":") and not cell.startswith(":")
                      else "center" if cell.startswith(":") and cell.endswith(":") else "")
    def cells(row, tag):
        out = []
        for i, c in enumerate(row):
            a = aligns[i] if i < len(aligns) else ""
            style = f' class="{a}"' if a else ""
            out.append(f"<{tag}{style}>{inline(c)}</{tag}>")
        return "".join(out)
    body = "".join(f"<tr>{cells(r, 'td')}</tr>" for r in rows[2:])
    return f"<table><thead><tr>{cells(rows[0], 'th')}</tr></thead><tbody>{body}</tbody></table>"


def to_html(md):
    lines = md.splitlines()
    out, i = [], 0
    while i < len(lines):
        line = lines[i]
        if not line.strip() or line.strip() == "---":
            i += 1
        elif line.startswith("```"):
            j = i + 1
            while j < len(lines) and not lines[j].startswith("```"):
                j += 1
            out.append("<pre>" + html.escape("\n".join(lines[i + 1:j]), quote=False) + "</pre>")
            i = j + 1
        elif m := re.match(r"#{1,6} ((?:Table|Figure) [\w.]+?)[:.] (.*)", line):
            # Some sections write captions as headings; show them like the others.
            out.append(f'<p class="caption"><strong>{m.group(1)}.</strong> {inline(m.group(2))}</p>')
            i += 1
        elif re.match(r"#{1,6} ", line):
            level = len(line) - len(line.lstrip("#"))
            out.append(f"<h{level}>{inline(line[level + 1:].strip())}</h{level}>")
            i += 1
        elif line.startswith("|"):
            j = i
            while j < len(lines) and lines[j].startswith("|"):
                j += 1
            out.append(table(lines[i:j]))
            i = j
        elif m := re.match(r"!\[(.*?)\]\((.+?)\)", line):
            src = (DOC / m.group(2)).resolve().as_uri()
            out.append(f'<figure><img src="{src}" alt="{html.escape(m.group(1))}"></figure>')
            i += 1
            following = next((l for l in lines[i:] if l.strip()), "")
            cap = re.match(r"((?:Figure) [\w.]+?)[:.] (.*)", m.group(1))
            if cap and not following.startswith("**Figure"):
                out.append(f'<p class="caption"><strong>{cap.group(1)}.</strong> {inline(cap.group(2))}</p>')
                following = out.pop()
                out.append(out.pop().replace("</figure>", following + "</figure>"))
        elif re.match(r"\s*([-*]|\d+\.) ", line):
            ordered = bool(re.match(r"\s*\d+\.", line))
            items, j = [], i
            while j < len(lines) and lines[j].strip():
                if re.match(r"\s*([-*]|\d+\.) ", lines[j]):
                    items.append(re.sub(r"^\s*([-*]|\d+\.) ", "", lines[j]))
                else:
                    items[-1] += "\n" + lines[j].strip() if items[-1].endswith("  ") \
                        else " " + lines[j].strip()
                j += 1
            tag = "ol" if ordered else "ul"
            out.append(f"<{tag}>" + "".join(f"<li>{inline(t)}</li>" for t in items) + f"</{tag}>")
            i = j
        else:
            j = i
            while j < len(lines) and lines[j].strip() and not re.match(
                    r"(#{1,6} |\||```|!\[|\s*([-*]|\d+\.) )", lines[j]):
                j += 1
            para = "\n".join(lines[i:j])
            cls = ' class="caption"' if re.match(r"\*\*(Table|Figure) ", para) else ""
            out.append(f"<p{cls}>{inline(para)}</p>")
            i = j
    return "\n".join(out)


# ---------------------------------------------------------------- output

CSS = """
@page { size: A4; margin: 14mm 15mm 14mm 15mm;
        @bottom-center { content: counter(page) " / " counter(pages);
                         font: 8pt 'Segoe UI', 'DejaVu Sans', sans-serif; color: #666; } }
body { font: 9.3pt/1.32 'Cambria', 'Georgia', 'DejaVu Serif', serif; color: #111; margin: 0; }
header { border-bottom: 1.5px solid #1f3b6f; margin-bottom: 8px; padding-bottom: 6px; }
header .course { font: 8.5pt 'Segoe UI', 'DejaVu Sans', sans-serif; color: #444; }
header h1 { font: 600 16pt 'Segoe UI', 'DejaVu Sans', sans-serif; margin: 3px 0 5px; color: #1f3b6f; }
header table { margin: 4px 0 0; }
h2 { font: 600 12pt 'Segoe UI', 'DejaVu Sans', sans-serif; color: #1f3b6f; margin: 12px 0 4px;
     break-after: avoid; }
h3 { font: 600 10.4pt 'Segoe UI', 'DejaVu Sans', sans-serif; margin: 9px 0 3px; break-after: avoid; }
h4 { font: 600 9.8pt 'Segoe UI', 'DejaVu Sans', sans-serif; margin: 7px 0 2px; break-after: avoid; }
p { margin: 0 0 5px; text-align: justify; hyphens: auto; }
ul, ol { margin: 0 0 5px; padding-left: 16px; }
li { margin: 0 0 2px; text-align: justify; }
code { font: 8.6pt 'Consolas', 'DejaVu Sans Mono', monospace; }
pre { font: 7.6pt/1.3 'Consolas', 'DejaVu Sans Mono', monospace; background: #f4f6f9;
      border: 1px solid #dde3ea; padding: 5px 7px; margin: 3px 0 4px; white-space: pre; overflow: hidden; }
table { border-collapse: collapse; width: 100%; margin: 2px 0 7px; font-size: 8.4pt; line-height: 1.28;
        break-inside: avoid; }
th { background: #e8edf4; text-align: left; font-weight: 600; }
th, td { border: 1px solid #c9d2de; padding: 1.5px 5px; vertical-align: top; }
td.right, th.right { text-align: right; } td.center, th.center { text-align: center; }
p.caption { margin: 6px 0 2px; font-size: 8.8pt; text-align: left; break-after: avoid; }
figure { margin: 3px 0; text-align: center; break-inside: avoid; }
figure img { max-width: 78%; max-height: 58mm; }
"""


def build():
    md, names = assemble()
    team = "".join(f"<tr><td>{html.escape(names[k])}</td><td>{role}</td></tr>" for k, role in
                   (("S1", "Student 1: mini-shell and redirection"),
                    ("S2", "Student 2: directory and inode analysis"),
                    ("S3", "Student 3: file operations and benchmark")))
    page = f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<title>SysProg Project 2: Custom Mini-Shell and File System Analysis Tool</title>
<style>{CSS}</style></head><body>
<header>
<div class="course">Sakarya University, Software Engineering Department · System Programming 2026-2027 Fall · Term Project 2</div>
<h1>Custom Mini-Shell and File System Analysis Tool: Technical Report</h1>
<table><thead><tr><th>Member</th><th>Module</th></tr></thead><tbody>{team}</tbody></table>
</header>
{to_html(md)}
</body></html>
"""
    OUT_HTML.write_text(page, encoding="utf-8")
    print(f"written: {OUT_HTML}")

    browser = find_browser()
    if browser is None:
        print("no Chrome or Chromium found: open the HTML file in a browser and print it to PDF")
        return
    subprocess.run([browser, "--headless=new", "--disable-gpu", "--no-pdf-header-footer",
                    "--allow-file-access-from-files", f"--print-to-pdf={OUT_PDF}",
                    OUT_HTML.resolve().as_uri()],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    clear_pdf_info(OUT_PDF)
    pages = len(re.findall(rb"/Type\s*/Page[^s]", OUT_PDF.read_bytes()))
    print(f"written: {OUT_PDF.relative_to(ROOT)} ({pages} pages)")
    if pages > 10:
        print("warning: the assignment allows at most 10 pages")


def clear_pdf_info(path):
    """Blank the document information dictionary (creator, producer, dates).

    Every entry is overwritten with spaces of the same length, so the byte
    offsets in the cross-reference table stay valid and no PDF library is needed.
    """
    data = bytearray(path.read_bytes())
    ref = re.search(rb"/Info\s+(\d+)\s+0\s+R", data)
    if ref is None:
        return
    obj = re.search(rb"\n" + ref.group(1) + rb"\s+0\s+obj\s*<<", data)
    if obj is None:
        return
    i = obj.end()
    while True:
        while data[i:i + 1].isspace():
            i += 1
        if data[i:i + 2] == b">>":
            break
        start = i                                    # key, e.g. /Creator
        i += 1
        while not (data[i:i + 1].isspace() or data[i:i + 1] in b"/(<"):
            i += 1
        while data[i:i + 1].isspace():
            i += 1
        if data[i:i + 1] == b"(":                    # literal string with nesting
            depth = 0
            while True:
                c = data[i:i + 1]
                if c == b"\\":
                    i += 2
                    continue
                depth += c == b"("
                depth -= c == b")"
                i += 1
                if depth == 0:
                    break
        elif data[i:i + 1] == b"<":                  # hexadecimal string
            i = data.index(b">", i) + 1
        else:                                        # name, number or reference
            m = re.compile(rb"[^/>]*").match(data, i)
            i = m.end()
        data[start:i] = b" " * (i - start)
    path.write_bytes(bytes(data))


def find_browser():
    for name in ("google-chrome", "chromium", "chromium-browser", "chrome", "msedge"):
        path = shutil.which(name)
        if path:
            return path
    for path in (r"C:\Program Files\Google\Chrome\Application\chrome.exe",
                 r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
                 "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"):
        if os.path.exists(path):
            return path
    return None


if __name__ == "__main__":
    build()
