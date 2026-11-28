#!/usr/bin/env python3
"""
Παράγει την αναφορά: διαβάζει το report/template.html και αντικαθιστά τα
placeholders με πίνακες/γραφήματα που προκύπτουν ΜΟΝΟ από τα αρχεία του results/.
Ό,τι λείπει εμφανίζεται ως ορατό TODO. Στο τέλος, αν βρεθεί Chrome/Chromium,
τυπώνει report/report.pdf.

Placeholders στο template:
  {{sysinfo}}            πίνακας με τα στοιχεία του συστήματος (results/sysinfo.txt)
  {{tests}}              σύνοψη των ελέγχων ορθότητας και του ThreadSanitizer
  {{inputs:1.X}}         οι ακριβείς είσοδοι της άσκησης, όπως βρίσκονται στο CSV
  {{table:NAME}}         πίνακας αποτελεσμάτων (βλ. TABLES παρακάτω)
  {{plot:FILE.png}}      γράφημα από το results/plots/
  {{TODO:κείμενο}}       ορατή σήμανση για ό,τι δεν έχει γίνει ακόμα

Χρήση: python3 scripts/make_report.py [results_dir]
"""
import html
import os
import re
import shutil
import subprocess
import sys

import pandas as pd

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = os.path.join(ROOT, sys.argv[1] if len(sys.argv) > 1 else "results")
SUM = os.path.join(RES, "summary")
REPORT = os.path.join(ROOT, "report")


def todo(text):
    return f'<p class="todo">TODO: {html.escape(text)}</p>'


def summary(name):
    path = os.path.join(SUM, name)
    return pd.read_csv(path) if os.path.exists(path) else None


def raw(name):
    path = os.path.join(RES, name)
    return pd.read_csv(path) if os.path.exists(path) else None


def fmt_t(x):
    """Χρόνος σε δευτερόλεπτα με λογικό πλήθος ψηφίων."""
    if pd.isna(x):
        return "–"
    if x >= 100:
        return f"{x:.1f}"
    if x >= 1:
        return f"{x:.3f}"
    if x >= 0.001:
        return f"{x:.4f}"
    return f"{x:.2e}"


def fmt_ms(x, sd=None):
    if pd.isna(x):
        return "–"
    s = f"{x * 1000:.3g}" if x * 1000 < 100 else f"{x * 1000:.0f}"
    if sd is not None and not pd.isna(sd):
        s += f' <span class="sd">±{sd * 1000:.2g}</span>'
    return s


def table(header, rows, cls=""):
    h = "".join(f"<th>{c}</th>" for c in header)
    b = "".join("<tr>" + "".join(f"<td>{c}</td>" for c in r) + "</tr>" for r in rows)
    return f'<table class="{cls}"><thead><tr>{h}</tr></thead><tbody>{b}</tbody></table>'


def lst(values):
    return ", ".join(str(v) for v in sorted(set(values)))


# ------------------------------------------------------------------ system / tests
def sysinfo():
    path = os.path.join(RES, "sysinfo.txt")
    if not os.path.exists(path):
        return todo("δεν υπάρχει results/sysinfo.txt (τρέξτε scripts/sysinfo.sh στο μηχάνημα των μετρήσεων)")
    keys = ["date", "hostname", "cpu_model", "sockets", "cores_per_socket", "threads_per_core",
            "physical_cores", "logical_cpus (nproc)", "numa_nodes",
            "cache_line (getconf LEVEL1_DCACHE_LINESIZE)", "cache_line (sysfs coherency_line_size)",
            "mem_total", "os", "kernel", "gcc"]
    vals = {}
    for ln in open(path, encoding="utf-8", errors="replace"):
        if ":" in ln and not ln.startswith(" "):
            k, v = ln.split(":", 1)
            vals.setdefault(k.strip(), v.strip())
        if ln.startswith("----"):
            break
    rows = [[html.escape(k), html.escape(vals.get(k, "–"))] for k in keys]
    caches = [ln.strip() for ln in open(path, encoding="utf-8", errors="replace") if ln.startswith("L")]
    out = table(["στοιχείο", "τιμή"], rows, "kv")
    if caches:
        out += "<p class='small'>Κρυφές μνήμες (cpu0, sysfs): " + "; ".join(html.escape(c) for c in caches) + "</p>"
    return out


def tests():
    out = []
    path = os.path.join(RES, "test_log.txt")
    if os.path.exists(path):
        lines = open(path, encoding="utf-8").read().splitlines()
        head = next((l for l in lines if l.startswith("#")), "")
        last = next((l for l in reversed(lines) if l.startswith("==")), "")
        fails = [l for l in lines if l.startswith("FAIL")]
        out.append(f"<p>Έλεγχοι ορθότητας (<code>scripts/test.sh</code>) {html.escape(head.lstrip('# '))}: "
                   f"<b>{html.escape(last.strip('= '))}</b>.</p>")
        if fails:
            out.append("<pre>" + html.escape("\n".join(fails)) + "</pre>")
    else:
        out.append(todo("δεν υπάρχει results/test_log.txt (scripts/test.sh στο Linux)"))
    path = os.path.join(RES, "tsan_log.txt")
    if os.path.exists(path):
        lines = [l for l in open(path, encoding="utf-8").read().splitlines() if l.startswith("rc=")]
        warn = [l for l in lines if "tsan_warnings=0" not in l]
        badrc = [l for l in lines if not l.startswith("rc=0 ")]
        out.append(f"<p>ThreadSanitizer (<code>scripts/test.sh --tsan</code>): {len(lines)} εκτελέσεις, "
                   f"<b>{len(warn)}</b> με προειδοποιήσεις, {len(badrc)} με μη μηδενικό κωδικό εξόδου.</p>")
        out.append("<pre class='small'>" + html.escape("\n".join(lines)) + "</pre>")
    else:
        out.append(todo("δεν υπάρχει results/tsan_log.txt (scripts/test.sh --tsan στο Linux)"))
    return "\n".join(out)


# ------------------------------------------------------------------ inputs
def inputs(ex):
    if ex == "1.1":
        d = raw("ex1_1_raw.csv")
        if d is None:
            return todo("δεν υπάρχουν μετρήσεις 1.1")
        return (f"<p class='inputs'>Είσοδοι: n ∈ {{{lst(d.n)}}}, p ∈ {{{lst(d.p)}}}, νήματα ∈ {{{lst(d.threads)}}}, "
                f"{d.rep.max()} εκτελέσεις ανά διαμόρφωση ({len(d)} συνολικά, μηχάνημα {lst(d.host)}).</p>")
    if ex == "1.2":
        d = raw("ex1_2_raw.csv")
        if d is None:
            return todo("δεν υπάρχουν μετρήσεις 1.2")
        return (f"<p class='inputs'>Είσοδοι: επαναλήψεις ανά νήμα ∈ {{{lst(d.iterations)}}}, νήματα ∈ {{{lst(d.threads)}}}, "
                f"mode ∈ {{mutex, rwlock, atomic}}, {d.rep.max()} εκτελέσεις ανά διαμόρφωση "
                f"({len(d)} συνολικά, μηχάνημα {lst(d.host)}).</p>")
    if ex == "1.3":
        d = raw("ex1_3_raw.csv")
        if d is None:
            return todo("δεν υπάρχουν μετρήσεις 1.3")
        skipped = os.path.join(RES, "ex1_3_skipped.txt")
        sk = ""
        if os.path.exists(skipped):
            sk = " Παραλείφθηκαν λόγω μνήμης: " + html.escape(open(skipped).read().strip().replace("\n", "; "))
        return (f"<p class='inputs'>Είσοδοι: στοιχεία ανά πίνακα ∈ {{{lst(d.elements)}}}, ακριβώς 4 νήματα, "
                f"εκδόσεις {{original, padded}} × {{-O0, -O2}}, {d.rep.max()} εκτελέσεις ανά διαμόρφωση "
                f"({len(d)} συνολικά, μηχάνημα {lst(d.host)}).{sk}</p>")
    if ex == "1.4":
        d = raw("ex1_4_raw.csv")
        if d is None:
            return todo("δεν υπάρχουν μετρήσεις 1.4")
        return (f"<p class='inputs'>Νήματα: {lst(d.threads)} σε όλα τα πειράματα· {d.rep.max()} εκτελέσεις ανά "
                f"διαμόρφωση ({len(d)} συνολικά, μηχάνημα {lst(d.host)}). Οι σταθερές τιμές κάθε πειράματος "
                f"φαίνονται στη λεζάντα του αντίστοιχου πίνακα.</p>")
    if ex == "1.5":
        d = raw("ex1_5_raw.csv")
        if d is None:
            return todo("δεν υπάρχουν μετρήσεις 1.5")
        return (f"<p class='inputs'>Είσοδοι: νήματα ∈ {{{lst(d.threads)}}}, N ∈ {{{lst(d.iterations)}}}, "
                f"{d.rep.max()} εκτελέσεις ανά διαμόρφωση ({len(d)} γραμμές, μηχάνημα {lst(d.host)}).</p>")
    return todo(f"άγνωστη άσκηση {ex}")


# ------------------------------------------------------------------ tables
def t11_time():
    s = summary("ex1_1_summary.csv")
    if s is None:
        return todo("πίνακας 1.1")
    threads = sorted(s.threads.unique())
    rows = []
    for (n, p), d in s.groupby(["n", "p"]):
        d = d.set_index("threads")
        ser, sd = d.serial_pooled_mean.iloc[0], d.serial_pooled_std.iloc[0]
        r = [n, p, fmt_t(d.init_time_mean.mean()), f"{fmt_t(ser)} <span class='sd'>±{fmt_t(sd)}</span>"]
        for t in threads:
            r.append(f"{fmt_t(d.parallel_time_mean.get(t))}<br><span class='sp'>S={d.speedup.get(t, float('nan')):.2f}</span>"
                     if t in d.index else "–")
        rows.append(r)
    hdr = ["n", "p", "T<sub>init</sub>", "T<sub>serial</sub>"] + [f"T<sub>par</sub> t={t}" for t in threads]
    return table(hdr, rows, "num")


def t11_overflow():
    s = summary("ex1_1_summary.csv")
    if s is None:
        return todo("πίνακας overflow 1.1")
    g = s.groupby(["n", "p"]).agg(max_value=("max_value", "max"), nonfinite=("nonfinite", "max"),
                                  ok=("all_verify_ok", "all")).reset_index()
    rows = [[r.n, r.p, f"{r.max_value:.3e}", int(r.nonfinite), "OK" if r.ok else "FAIL"] for r in g.itertuples()]
    return table(["n", "p", "μέγιστο στοιχείο A<sup>p</sup>", "inf/nan", "verify (όλες)"], rows, "num")


def t11_probe():
    d = raw("ex1_1_overflow.csv")
    if d is None:
        return todo("έλεγχος overflow (n=1024, p κοντά στο 115) στο Linux")
    rows = [[r.n, r.p, r.threads, f"{r.max_value:.3e}" if r.nonfinite == 0 else "–", int(r.nonfinite), r.verify]
            for r in d.sort_values("p").itertuples()]
    return ("<p class='caption'>Έλεγχος του ορίου: n = 1024, μία εκτέλεση ανά p, μηχάνημα " + lst(d.host) +
            ". «μέγιστο»: το μεγαλύτερο πεπερασμένο στοιχείο· «inf/nan»: πλήθος μη πεπερασμένων στοιχείων (από n² = 1,048,576).</p>" +
            table(["n", "p", "νήματα", "μέγιστο στοιχείο", "inf/nan", "verify"], rows, "num"))


def t12():
    s = summary("ex1_2_summary.csv")
    if s is None:
        return todo("πίνακας 1.2")
    threads = sorted(s.threads.unique())
    rows = []
    for (it, m), d in s.groupby(["iterations", "mode"], sort=False):
        d = d.set_index("threads")
        rows.append([f"{it:,}", m] + [fmt_ms(d.time_mean.get(t), d.time_std.get(t)) for t in threads])
    order = {"mutex": 0, "rwlock": 1, "atomic": 2}
    rows.sort(key=lambda r: (int(r[0].replace(",", "")), order.get(r[1], 9)))
    return table(["επαν./νήμα", "mode"] + [f"t={t}" for t in threads], rows, "num") + \
        "<p class='small'>Χρόνος σε ms (μέσος όρος ± τυπική απόκλιση).</p>"


def t13():
    s = summary("ex1_3_summary.csv")
    if s is None:
        return todo("πίνακας 1.3")
    rows = []
    for r in s.sort_values(["opt", "elements", "version"]).itertuples():
        rows.append([f"-{r.opt}", r.version, f"{r.elements:,}", fmt_ms(r.serial_time_mean, r.serial_time_std),
                     fmt_ms(r.parallel_time_mean, r.parallel_time_std), f"{r.speedup:.2f}",
                     "OK" if r.all_verify_ok else "FAIL"])
    return table(["opt", "έκδοση", "στοιχεία/πίνακα", "T<sub>serial</sub> (ms)", "T<sub>par</sub> (ms)",
                  "S", "verify"], rows, "num")


EX14 = {"accounts": ("accounts", "λογαριασμοί"), "tx": ("tx_per_thread", "συναλλαγές/νήμα"),
        "read": ("read_percent", "% ερωτήσεων"), "sleep_read": ("read_percent", "% ερωτήσεων"),
        "sleep_accounts": ("accounts", "λογαριασμοί")}


def t14(exp):
    s = summary("ex1_4_summary.csv")
    if s is None:
        return todo(f"πίνακας 1.4 ({exp})")
    d = s[s.experiment == exp]
    if d.empty:
        return todo(f"δεν υπάρχουν μετρήσεις 1.4 ({exp})")
    col, label = EX14[exp]
    fixed = [c for c in ["accounts", "tx_per_thread", "read_percent", "threads", "sleep_us"] if c != col]
    names = {"accounts": "λογαριασμοί", "tx_per_thread": "συναλλαγές/νήμα", "read_percent": "% ερωτήσεων",
             "threads": "νήματα", "sleep_us": "sleep_us"}
    cap = ", ".join(f"{names[c]} = {lst(d[c])}" for c in fixed)
    rows = []
    for v, dv in d.groupby(col):
        dv = dv.set_index("scheme")
        rows.append([f"{v:,}"] + [fmt_ms(dv.parallel_time_mean.get(sc), dv.parallel_time_std.get(sc))
                                  if sc in dv.index else "–" for sc in ["cm", "fm", "cr", "fr"]])
    ok = "όλες verify OK" if d.all_verify_ok.all() else "<b>ΥΠΑΡΧΕΙ verify FAIL</b>"
    return (f"<p class='caption'>Σταθερά: {cap}. Χρόνος σε ms (μέσος ± τυπ. απόκλιση), {ok}.</p>" +
            table([label, "cm", "fm", "cr", "fr"], rows, "num"))


def t15():
    s = summary("ex1_5_summary.csv")
    if s is None:
        return todo("πίνακας 1.5")
    order = ["pthread", "cond", "sense", "tree"]
    rows = []
    for (n, t), d in s.groupby(["iterations", "threads"]):
        d = d.set_index("barrier")
        r = [f"{n:,}", t]
        for b in order:
            if b not in d.index:
                r.append("–")
                continue
            x = d.loc[b]
            if x.ok > 0:
                cell = f"{x.time_per_barrier_us_mean:.3g}"
                if x.ok < x.runs:
                    cell += f" <span class='sd'>({int(x.ok)}/{int(x.runs)} ok)</span>"
            elif x.timeout > 0:
                cell = "timeout"
            elif x.skipped > 0:
                cell = "παραλείφθηκε"
            else:
                cell = "σφάλμα"
            r.append(cell)
        rows.append(r)
    return table(["N", "νήματα"] + order, rows, "num") + \
        "<p class='small'>μs ανά φράγμα (μέσος όρος των επιτυχημένων εκτελέσεων). «timeout»: καμία εκτέλεση δεν " \
        "τελείωσε μέσα στο όριο· «παραλείφθηκε»: δεν δοκιμάστηκε επειδή μικρότερο N είχε ήδη timeout.</p>"


TABLES = {
    "1.1_time": t11_time, "1.1_overflow": t11_overflow, "1.1_probe": t11_probe, "1.2": t12, "1.3": t13,
    "1.4_accounts": lambda: t14("accounts"), "1.4_tx": lambda: t14("tx"), "1.4_read": lambda: t14("read"),
    "1.4_sleep_read": lambda: t14("sleep_read"), "1.4_sleep_accounts": lambda: t14("sleep_accounts"),
    "1.5": t15,
}


def plot(name):
    path = os.path.join(RES, "plots", name)
    if not os.path.exists(path):
        return todo(f"γράφημα {name}")
    rel = os.path.relpath(path, REPORT)
    return f'<img class="plot" src="{rel}" alt="{name}">'


def render():
    tpl = open(os.path.join(REPORT, "template.html"), encoding="utf-8").read()

    def repl(m):
        kind, _, arg = m.group(1).partition(":")
        if kind == "sysinfo":
            return sysinfo()
        if kind == "tests":
            return tests()
        if kind == "inputs":
            return inputs(arg)
        if kind == "table":
            return TABLES[arg]() if arg in TABLES else todo(f"άγνωστος πίνακας {arg}")
        if kind == "plot":
            return plot(arg)
        if kind == "TODO":
            return todo(arg)
        return m.group(0)

    out = re.sub(r"\{\{(.+?)\}\}", repl, tpl)
    path = os.path.join(REPORT, "report.html")
    open(path, "w", encoding="utf-8").write(out)
    n_todo = out.count('class="todo"')
    print(f"-> {path}  ({n_todo} TODO)")
    return path


def to_pdf(html_path):
    candidates = ["/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
                  shutil.which("chromium") or "", shutil.which("chromium-browser") or "",
                  shutil.which("google-chrome") or ""]
    chrome = next((c for c in candidates if c and os.path.exists(c)), None)
    if not chrome:
        print("Chrome/Chromium not found: open report/report.html in a browser and print to PDF")
        return
    pdf = os.path.join(REPORT, "report.pdf")
    subprocess.run([chrome, "--headless", "--disable-gpu", "--no-pdf-header-footer",
                    f"--print-to-pdf={pdf}", "file://" + html_path],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    print(f"-> {pdf}")


if __name__ == "__main__":
    to_pdf(render())
