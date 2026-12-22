"""
CS3005 MiniLang Experimental Runner
Generates Experiment A & B programs, runs each condition 5 times via ./build/benchmark,
saves raw & summary CSV files, prints Markdown tables, and generates two charts.
"""

import csv
import os
import statistics
import subprocess
import sys
from pathlib import Path

ROOT_DIR = Path(__file__).resolve().parent.parent
BENCHMARK_BIN = ROOT_DIR / "build" / "benchmark"
GEN_DIR = ROOT_DIR / "experiments" / "generated"
RES_DIR = ROOT_DIR / "experiments" / "results"

RUNS = 5

EXP_A_CONDITIONS = [
    (100, 200),
    (1000, 50),
    (10000, 5),
]

EXP_B_CONDITIONS = [
    (1000, 50, 10_000_000),
    (10000, 10, 10_000_000),
    (100000, 3, 10_000_000),
]


def generate_exp_a_file(num_stmts: int) -> Path:
    path = GEN_DIR / f"exp_a_{num_stmts}.ml"
    with path.open("w", encoding="utf-8") as f:
        f.write("let x = 0;\n")
        for _ in range(num_stmts):
            f.write("x = x + 1;\n")
        f.write("print(x);\n")
    return path


def generate_exp_b_file(iterations: int) -> Path:
    path = GEN_DIR / f"exp_b_{iterations}.ml"
    code = (
        "let i = 0;\n"
        "let total = 0;\n"
        f"while (i < {iterations}) {{\n"
        "    total = total + i;\n"
        "    i = i + 1;\n"
        "}\n"
        "print(total);\n"
    )
    path.write_text(code, encoding="utf-8")
    return path


def run_benchmark(ml_path: Path, batch: int, max_steps: int = 10_000_000) -> dict:
    cmd = [
        str(BENCHMARK_BIN),
        "--batch",
        str(batch),
        "--max-steps",
        str(max_steps),
        str(ml_path),
    ]
    proc = subprocess.run(cmd, capture_output=True, text=True, check=True)
    parts = proc.stdout.strip().split(",")
    if len(parts) != 6:
        raise RuntimeError(f"Unexpected benchmark output: {proc.stdout!r}")
    return {
        "lex_ms": float(parts[0]),
        "parse_ms": float(parts[1]),
        "exec_ms": float(parts[2]),
        "tokens": int(parts[3]),
        "ast_nodes": int(parts[4]),
        "steps": int(parts[5]),
    }


def summarize(values: list[float]) -> tuple[float, float]:
    mean = statistics.mean(values)
    stdev = statistics.stdev(values) if len(values) > 1 else 0.0
    return mean, stdev


def run_experiment_a() -> list[dict]:
    raw_rows = []
    summary_rows = []

    for count, batch in EXP_A_CONDITIONS:
        ml_path = generate_exp_a_file(count)
        lex_vals, parse_vals, exec_vals = [], [], []
        tokens = ast_nodes = steps = 0

        for run_idx in range(1, RUNS + 1):
            res = run_benchmark(ml_path, batch=batch)
            lex_vals.append(res["lex_ms"])
            parse_vals.append(res["parse_ms"])
            exec_vals.append(res["exec_ms"])
            tokens = res["tokens"]
            ast_nodes = res["ast_nodes"]
            steps = res["steps"]

            raw_rows.append({
                "statements": count,
                "batch": batch,
                "run": run_idx,
                **res,
            })

        lex_mean, lex_sd = summarize(lex_vals)
        parse_mean, parse_sd = summarize(parse_vals)
        exec_mean, exec_sd = summarize(exec_vals)

        summary_rows.append({
            "statements": count,
            "batch": batch,
            "tokens": tokens,
            "ast_nodes": ast_nodes,
            "lex_mean_ms": lex_mean,
            "lex_sd_ms": lex_sd,
            "parse_mean_ms": parse_mean,
            "parse_sd_ms": parse_sd,
            "exec_mean_ms": exec_mean,
            "exec_sd_ms": exec_sd,
        })

    with (RES_DIR / "experiment_a_raw.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(raw_rows[0].keys()))
        writer.writeheader()
        writer.writerows(raw_rows)

    with (RES_DIR / "experiment_a_summary.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(summary_rows[0].keys()))
        writer.writeheader()
        writer.writerows(summary_rows)

    return summary_rows


def run_experiment_b() -> list[dict]:
    raw_rows = []
    summary_rows = []

    for iters, batch, max_steps in EXP_B_CONDITIONS:
        ml_path = generate_exp_b_file(iters)
        lex_vals, parse_vals, exec_vals = [], [], []
        tokens = ast_nodes = steps = 0

        for run_idx in range(1, RUNS + 1):
            res = run_benchmark(ml_path, batch=batch, max_steps=max_steps)
            lex_vals.append(res["lex_ms"])
            parse_vals.append(res["parse_ms"])
            exec_vals.append(res["exec_ms"])
            tokens = res["tokens"]
            ast_nodes = res["ast_nodes"]
            steps = res["steps"]

            raw_rows.append({
                "iterations": iters,
                "batch": batch,
                "run": run_idx,
                **res,
            })

        lex_mean, lex_sd = summarize(lex_vals)
        parse_mean, parse_sd = summarize(parse_vals)
        exec_mean, exec_sd = summarize(exec_vals)

        summary_rows.append({
            "iterations": iters,
            "batch": batch,
            "tokens": tokens,
            "ast_nodes": ast_nodes,
            "steps": steps,
            "lex_mean_ms": lex_mean,
            "parse_mean_ms": parse_mean,
            "exec_mean_ms": exec_mean,
            "exec_sd_ms": exec_sd,
        })

    with (RES_DIR / "experiment_b_raw.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(raw_rows[0].keys()))
        writer.writeheader()
        writer.writerows(raw_rows)

    with (RES_DIR / "experiment_b_summary.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(summary_rows[0].keys()))
        writer.writeheader()
        writer.writerows(summary_rows)

    return summary_rows


def print_tables(exp_a: list[dict], exp_b: list[dict]) -> None:
    print("\n=== Experiment A: Increasing Source Program Size (5 runs each) ===")
    print("| Statements | Tokens | AST Nodes | Lex (ms, mean ± sd) | Parse (ms, mean ± sd) | Exec (ms, mean ± sd) |")
    print("|---:|---:|---:|---:|---:|---:|")
    for r in exp_a:
        print(
            f"| {r['statements']:,} | {r['tokens']:,} | {r['ast_nodes']:,} | "
            f"{r['lex_mean_ms']:.4f} ± {r['lex_sd_ms']:.4f} | "
            f"{r['parse_mean_ms']:.4f} ± {r['parse_sd_ms']:.4f} | "
            f"{r['exec_mean_ms']:.4f} ± {r['exec_sd_ms']:.4f} |"
        )

    print("\n=== Experiment B: Increasing Loop Workload (5 runs each) ===")
    print("| Iterations | Tokens | AST Nodes | Steps | Lex (ms) | Parse (ms) | Exec (ms, mean ± sd) |")
    print("|---:|---:|---:|---:|---:|---:|---:|")
    for r in exp_b:
        print(
            f"| {r['iterations']:,} | {r['tokens']} | {r['ast_nodes']} | {r['steps']:,} | "
            f"{r['lex_mean_ms']:.5f} | {r['parse_mean_ms']:.5f} | "
            f"{r['exec_mean_ms']:.4f} ± {r['exec_sd_ms']:.4f} |"
        )


def generate_charts(exp_a: list[dict], exp_b: list[dict]) -> None:
    try:
        import matplotlib.pyplot as plt
    except ImportError:
        print("\n[Warning] matplotlib not installed; skipping PNG charts.")
        print("Install it with: pip install matplotlib (or pacman -S python-matplotlib)")
        return

    stmts = [r["statements"] for r in exp_a]
    plt.figure(figsize=(8, 5))
    plt.errorbar(stmts, [r["lex_mean_ms"] for r in exp_a], yerr=[r["lex_sd_ms"] for r in exp_a],
                 marker="o", capsize=4, label="Lexical Analysis")
    plt.errorbar(stmts, [r["parse_mean_ms"] for r in exp_a], yerr=[r["parse_sd_ms"] for r in exp_a],
                 marker="s", capsize=4, label="Parsing (AST Construction)")
    plt.errorbar(stmts, [r["exec_mean_ms"] for r in exp_a], yerr=[r["exec_sd_ms"] for r in exp_a],
                 marker="^", capsize=4, label="Execution")
    plt.title("Experiment A: Stage Time vs. Source Program Size")
    plt.xlabel("Number of Repeated Assignment Statements")
    plt.ylabel("Time per Run (ms)")
    plt.grid(True, linestyle="--", alpha=0.5)
    plt.legend()
    plt.tight_layout()
    plt.savefig(RES_DIR / "chart_experiment_a.png", dpi=150)
    plt.close()

    iters = [r["iterations"] for r in exp_b]
    plt.figure(figsize=(8, 5))
    plt.errorbar(iters, [r["exec_mean_ms"] for r in exp_b], yerr=[r["exec_sd_ms"] for r in exp_b],
                 marker="o", color="#d62728", capsize=4, label="Execution Time")
    plt.title("Experiment B: Execution Time vs. Loop Iteration Count")
    plt.xlabel("While-Loop Iterations")
    plt.ylabel("Execution Time per Run (ms)")
    plt.grid(True, linestyle="--", alpha=0.5)
    plt.legend()
    plt.tight_layout()
    plt.savefig(RES_DIR / "chart_experiment_b.png", dpi=150)
    plt.close()

    print(f"\nCharts saved to:\n  - {RES_DIR / 'chart_experiment_a.png'}\n  - {RES_DIR / 'chart_experiment_b.png'}")


def main() -> int:
    if not BENCHMARK_BIN.exists():
        print(f"Error: {BENCHMARK_BIN} not found. Run 'make benchmark' first.", file=sys.stderr)
        return 1

    GEN_DIR.mkdir(parents=True, exist_ok=True)
    RES_DIR.mkdir(parents=True, exist_ok=True)

    exp_a = run_experiment_a()
    exp_b = run_experiment_b()
    print_tables(exp_a, exp_b)
    generate_charts(exp_a, exp_b)
    print(f"\nRaw and summary CSVs saved in: {RES_DIR}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())