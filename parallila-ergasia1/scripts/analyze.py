#!/usr/bin/env python3
"""
Επεξεργασία των μετρήσεων: διαβάζει τα results/ex1_X_raw.csv (μία γραμμή ανά
εκτέλεση), υπολογίζει μέσο όρο, τυπική απόκλιση και πλήθος εκτελέσεων ανά
διαμόρφωση, επιτάχυνση/αποδοτικότητα όπου υπάρχει σειριακή εκδοχή, και φτιάχνει
γραφήματα.

Χρήση:  python3 scripts/analyze.py [results_dir]      (προεπιλογή: results)
Έξοδος: <results_dir>/summary/ex1_X_*.csv  και  <results_dir>/plots/ex1_X_*.png

Κανένας αριθμός δεν επινοείται: ό,τι δεν υπάρχει στα CSV απλώς λείπει.
"""
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pandas as pd

RES = sys.argv[1] if len(sys.argv) > 1 else "results"
SUM = os.path.join(RES, "summary")
PLOTS = os.path.join(RES, "plots")
os.makedirs(SUM, exist_ok=True)
os.makedirs(PLOTS, exist_ok=True)

# Κατηγορικά χρώματα σε σταθερή σειρά (ελεγμένα για αχρωματοψία με validate_palette.js).
# Κάθε σειρά έχει και δικό της σύμβολο, ώστε να ξεχωρίζει και σε ασπρόμαυρη εκτύπωση.
COLORS = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac"]
MARKERS = ["o", "s", "^", "D", "v"]
INK, INK2, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"

plt.rcParams.update({
    "font.family": "DejaVu Sans", "font.size": 9,
    "axes.edgecolor": AXIS, "axes.linewidth": 0.8, "axes.labelcolor": INK2,
    "axes.titlesize": 10, "axes.titlecolor": INK,
    "xtick.color": INK2, "ytick.color": INK2,
    "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.6, "grid.linestyle": "-",
    "axes.spines.top": False, "axes.spines.right": False,
    "legend.frameon": False, "legend.fontsize": 8,
    "savefig.dpi": 160, "savefig.bbox": "tight",
})


def load(name):
    path = os.path.join(RES, name)
    if not os.path.exists(path):
        print(f"skip: {path} not found")
        return None
    df = pd.read_csv(path)
    print(f"{path}: {len(df)} rows, hosts={sorted(df['host'].unique())}")
    return df


def agg(df, keys, cols):
    """Μέσος όρος, τυπική απόκλιση και πλήθος για κάθε στήλη του cols, ανά keys."""
    g = df.groupby(keys)
    out = g[cols].agg(["mean", "std", "count"])
    out.columns = [f"{c}_{s}" for c, s in out.columns]
    return out.reset_index()


def save(df, name):
    path = os.path.join(SUM, name)
    df.to_csv(path, index=False, float_format="%.6g")
    print(f"  -> {path}")


def line(ax, x, y, i, label, yerr=None):
    ax.errorbar(x, y, yerr=yerr, color=COLORS[i % len(COLORS)], marker=MARKERS[i % len(MARKERS)],
                markersize=5, linewidth=1.6, capsize=2, elinewidth=0.8, label=label,
                markeredgecolor="white", markeredgewidth=0.8)


def pow10(x):
    """Ετικέτα 10^k για δυνάμεις του 10, αλλιώς ο αριθμός με διαχωριστικά χιλιάδων."""
    x = int(x)
    k = len(str(x)) - 1
    return f"$10^{{{k}}}$" if x == 10 ** k else f"{x:,}"


def finish(fig, name):
    path = os.path.join(PLOTS, name)
    fig.savefig(path)
    plt.close(fig)
    print(f"  -> {path}")


# ----------------------------------------------------------------------------- 1.1
def ex11():
    df = load("ex1_1_raw.csv")
    if df is None:
        return
    bad = df[df["verify"] != "OK"]
    if len(bad):
        print(f"  WARNING: {len(bad)} runs without verify OK")
    s = agg(df, ["n", "p", "threads"], ["init_time", "serial_time", "parallel_time"])
    # Ο σειριακός χρόνος δεν εξαρτάται από το πλήθος νημάτων: για κάθε (n, p) παίρνουμε
    # τον μέσο όρο ΟΛΩΝ των σειριακών μετρήσεων και διαιρούμε με τον μέσο παράλληλο χρόνο.
    pooled = df.groupby(["n", "p"])["serial_time"].agg(["mean", "std", "count"])
    pooled.columns = ["serial_pooled_mean", "serial_pooled_std", "serial_pooled_count"]
    s = s.merge(pooled.reset_index(), on=["n", "p"])
    s["speedup"] = s["serial_pooled_mean"] / s["parallel_time_mean"]
    s["efficiency"] = s["speedup"] / s["threads"]
    ok = df.groupby(["n", "p", "threads"])["verify"].apply(lambda v: (v == "OK").all()).values
    s["all_verify_ok"] = ok
    mx = df.groupby(["n", "p", "threads"])[["max_value", "nonfinite"]].max().reset_index()
    s = s.merge(mx, on=["n", "p", "threads"])
    save(s, "ex1_1_summary.csv")

    ps = sorted(s["p"].unique())
    fig, axes = plt.subplots(1, len(ps), figsize=(3.6 * len(ps), 3.2), sharey=True, squeeze=False)
    for ax, p in zip(axes[0], ps):
        d = s[s["p"] == p]
        th = sorted(d["threads"].unique())
        ax.plot(th, th, color=AXIS, linewidth=1, label="ιδανική (= νήματα)")
        for i, n in enumerate(sorted(d["n"].unique())):
            dn = d[d["n"] == n].sort_values("threads")
            line(ax, dn["threads"], dn["speedup"], i, f"n={n}")
        ax.set_xscale("log", base=2)
        ax.set_xticks(sorted(d["threads"].unique()))
        ax.set_xticklabels(sorted(d["threads"].unique()))
        ax.set_title(f"p = {p}")
        ax.set_xlabel("νήματα")
    axes[0][0].set_ylabel("επιτάχυνση  T_serial / T_parallel")
    axes[0][-1].legend(loc="upper left")
    finish(fig, "ex1_1_speedup.png")


# ----------------------------------------------------------------------------- 1.2
def ex12():
    df = load("ex1_2_raw.csv")
    if df is None:
        return
    df["ns_per_inc"] = df["time"] / (df["threads"] * df["iterations"]) * 1e9
    s = agg(df, ["iterations", "threads", "mode"], ["time", "ns_per_inc"])
    s["all_verify_ok"] = df.groupby(["iterations", "threads", "mode"])["verify"].apply(
        lambda v: (v == "OK").all()).values
    save(s, "ex1_2_summary.csv")

    its = sorted(s["iterations"].unique())
    fig, axes = plt.subplots(1, len(its), figsize=(3.6 * len(its), 3.2), sharey=True, squeeze=False)
    for ax, it in zip(axes[0], its):
        d = s[s["iterations"] == it]
        for i, m in enumerate(["mutex", "rwlock", "atomic"]):
            dm = d[d["mode"] == m].sort_values("threads")
            line(ax, dm["threads"], dm["time_mean"], i, m, dm["time_std"])
        ax.set_xscale("log", base=2)
        ax.set_yscale("log")
        ax.set_xticks(sorted(d["threads"].unique()))
        ax.set_xticklabels(sorted(d["threads"].unique()))
        ax.set_title(f"{it:,} επαναλήψεις ανά νήμα")
        ax.set_xlabel("νήματα")
    axes[0][0].set_ylabel("χρόνος (s, λογαριθμική κλίμακα)")
    axes[0][-1].legend(loc="upper left")
    finish(fig, "ex1_2_time.png")


# ----------------------------------------------------------------------------- 1.3
def ex13():
    df = load("ex1_3_raw.csv")
    if df is None:
        return
    s = agg(df, ["opt", "version", "elements"], ["init_time", "serial_time", "parallel_time"])
    s["speedup"] = s["serial_time_mean"] / s["parallel_time_mean"]
    s["all_verify_ok"] = df.groupby(["opt", "version", "elements"])["verify"].apply(
        lambda v: (v == "OK").all()).values
    save(s, "ex1_3_summary.csv")

    opts = [o for o in ["O0", "O2"] if o in s["opt"].unique()]
    fig, axes = plt.subplots(1, len(opts), figsize=(4.2 * len(opts), 3.2), sharey=True, squeeze=False)
    for ax, o in zip(axes[0], opts):
        d = s[s["opt"] == o]
        sizes = sorted(d["elements"].unique())
        w = 0.36
        for i, v in enumerate(["original", "padded"]):
            dv = d[d["version"] == v].set_index("elements").reindex(sizes)
            xs = [k + (i - 0.5) * (w + 0.02) for k in range(len(sizes))]
            ax.bar(xs, dv["speedup"], width=w, color=COLORS[i], label=v,
                   edgecolor="white", linewidth=1)
        ax.axhline(1, color=AXIS, linewidth=1)
        ax.set_xticks(range(len(sizes)))
        ax.set_xticklabels([pow10(x) for x in sizes])
        ax.set_title(f"-{o}")
        ax.set_xlabel("στοιχεία ανά πίνακα")
        ax.grid(axis="x", visible=False)
    axes[0][0].set_ylabel("επιτάχυνση (4 νήματα)")
    axes[0][-1].legend(loc="upper left")
    finish(fig, "ex1_3_speedup.png")


# ----------------------------------------------------------------------------- 1.4
EX14 = {   # experiment -> (στήλη που αλλάζει, τίτλος, λογαριθμικός άξονας x)
    "accounts": ("accounts", "μεταβολή λογαριασμών", True),
    "tx": ("tx_per_thread", "μεταβολή συναλλαγών ανά νήμα", True),
    "read": ("read_percent", "μεταβολή % ερωτήσεων", False),
    "sleep_read": ("read_percent", "με sleep: μεταβολή % ερωτήσεων", False),
    "sleep_accounts": ("accounts", "με sleep: μεταβολή λογαριασμών", True),
}
LABEL14 = {"accounts": "λογαριασμοί", "tx_per_thread": "συναλλαγές ανά νήμα",
           "read_percent": "% ερωτήσεων υπολοίπου"}


def ex14():
    df = load("ex1_4_raw.csv")
    if df is None:
        return
    keys = ["experiment", "accounts", "tx_per_thread", "read_percent", "threads", "sleep_us", "scheme"]
    s = agg(df, keys, ["parallel_time"])
    s["all_verify_ok"] = df.groupby(keys)["verify"].apply(lambda v: (v == "OK").all()).values
    save(s, "ex1_4_summary.csv")

    for group, exps in [("nosleep", ["accounts", "tx", "read"]), ("sleep", ["sleep_read", "sleep_accounts"])]:
        exps = [e for e in exps if e in s["experiment"].unique()]
        if not exps:
            continue
        fig, axes = plt.subplots(1, len(exps), figsize=(3.8 * len(exps), 3.2), squeeze=False)
        for ax, e in zip(axes[0], exps):
            col, title, logx = EX14[e]
            d = s[s["experiment"] == e]
            for i, sc in enumerate(["cm", "fm", "cr", "fr"]):
                dd = d[d["scheme"] == sc].sort_values(col)
                line(ax, dd[col], dd["parallel_time_mean"], i, sc, dd["parallel_time_std"])
            if logx:
                ax.set_xscale("log")
            if e == "tx":
                ax.set_yscale("log")
            ax.set_title(title)
            ax.set_xlabel(LABEL14[col])
            ax.set_ylabel("χρόνος (s)")
        axes[0][-1].legend(loc="best")
        finish(fig, f"ex1_4_{group}.png")


# ----------------------------------------------------------------------------- 1.5
def ex15():
    df = load("ex1_5_raw.csv")
    if df is None:
        return
    keys = ["barrier", "threads", "iterations"]
    okd = df[df["status"] == "ok"]
    s = agg(okd, keys, ["time", "time_per_barrier_us"])
    st = df.groupby(keys)["status"].agg(
        runs="count",
        ok=lambda v: (v == "ok").sum(),
        timeout=lambda v: (v == "timeout").sum(),
        skipped=lambda v: (v == "skipped").sum()).reset_index()
    s = st.merge(s, on=keys, how="left")
    save(s, "ex1_5_summary.csv")

    order = ["pthread", "cond", "sense", "tree"]
    ns = sorted(s["iterations"].unique())
    fig, axes = plt.subplots(1, len(ns), figsize=(3.4 * len(ns), 3.2), squeeze=False)
    nproc = None
    if os.path.exists(os.path.join(RES, "sysinfo.txt")):
        for ln in open(os.path.join(RES, "sysinfo.txt")):
            if ln.startswith("logical_cpus"):
                nproc = int(ln.split(":")[1])
    for ax, n in zip(axes[0], ns):
        d = s[(s["iterations"] == n) & (s["ok"] > 0)]
        for i, b in enumerate(order):
            db = d[d["barrier"] == b].sort_values("threads")
            if len(db):
                line(ax, db["threads"], db["time_per_barrier_us_mean"], i, b)
        if nproc:
            ax.axvline(nproc, color=AXIS, linewidth=1)
        ax.set_xscale("log", base=2)
        ax.set_yscale("log")
        th = sorted(d["threads"].unique())
        ax.set_xticks(th)
        ax.set_xticklabels(th)
        ax.set_title(f"N = {n:,}")
        ax.set_xlabel("νήματα" + (f"  (γραμμή: {nproc} λογικοί πυρήνες)" if nproc else ""))
    axes[0][0].set_ylabel("μs ανά φράγμα (λογαριθμική)")
    axes[0][-1].legend(loc="upper left")
    finish(fig, "ex1_5_per_barrier.png")


if __name__ == "__main__":
    for f in (ex11, ex12, ex13, ex14, ex15):
        f()
