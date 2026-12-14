"""Validate paired benchmark runs, export medians and draw build and search plots."""

import argparse
import csv
import math
from collections import defaultdict
from pathlib import Path
from statistics import median

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt


ORDERS = {
    "ascending": "Прямой порядок по ID",
    "descending": "Обратный порядок по ID",
    "random": "Случайный порядок",
}
BACKENDS = {"avl": ("AVL", "#17689c", "o"), "array": ("Массив", "#b85527", "s")}
SEARCHES = {
    "find_id_hit": ("ID найден", "нс/запрос", 1),
    "find_id_miss": ("ID отсутствует", "нс/запрос", 1),
    "find_last_name_year_range": ("Фамилия и диапазон годов", "мкс/запрос", 1000),
}
OPERATIONS = ("build", *SEARCHES)


def read_results(path):
    groups = defaultdict(dict)
    with path.open(encoding="utf-8", newline="") as source:
        for row in csv.DictReader(source):
            n, repeat, seed = (int(row[field]) for field in ("n", "repeat", "seed"))
            order, backend, operation = (row[field] for field in ("order", "backend", "operation"))
            count, matches = (int(row[field]) for field in ("operations", "matches"))
            total_ms = float(row["total_ms"])
            ns_per_op = float(row["ns_per_operation"])
            key = (n, order, operation, backend)
            if (n <= 0 or repeat < 0 or order not in ORDERS or backend not in BACKENDS
                    or operation not in OPERATIONS or count <= 0 or matches < 0):
                raise ValueError(f"invalid measurement: {row}")
            if (not math.isfinite(total_ms) or total_ms <= 0
                    or not math.isclose(ns_per_op, total_ms * 1_000_000 / count, rel_tol=1e-9)):
                raise ValueError(f"invalid elapsed time: {row}")
            if repeat in groups[key]:
                raise ValueError(f"duplicate measurement: {key}, {repeat}")
            groups[key][repeat] = (seed, count, matches, total_ms, ns_per_op)

    if not groups:
        raise ValueError("the CSV contains no measurements")
    sizes = sorted({n for n, _, _, _ in groups})
    repeats = set(next(iter(groups.values())))
    if repeats != set(range(len(repeats))):
        raise ValueError("repeats must start at zero and have no gaps")

    summary = {}
    for n in sizes:
        for order in ORDERS:
            for operation in OPERATIONS:
                avl = groups.get((n, order, operation, "avl"), {})
                array = groups.get((n, order, operation, "array"), {})
                if set(avl) != repeats or set(array) != repeats:
                    raise ValueError(f"incomplete repeats: {n}, {order}, {operation}")
                if any(avl[repeat][:3] != array[repeat][:3] for repeat in repeats):
                    raise ValueError(f"workloads differ between backends: {n}, {order}, {operation}")
                for backend, values in (("avl", avl), ("array", array)):
                    summary[n, order, operation, backend] = (
                        median(row[3] for row in values.values()),
                        median(row[4] for row in values.values()),
                    )
    return summary, sizes, len(repeats)


def draw_lines(axis, summary, sizes, order, operation, column, scale):
    for backend, (label, color, marker) in BACKENDS.items():
        values = [summary[n, order, operation, backend][column] / scale for n in sizes]
        axis.plot(sizes, values, color=color, marker=marker, linewidth=1.9, label=label)
    axis.set_xscale("log")
    axis.set_xticks(sizes, [f"{n:,}".replace(",", " ") for n in sizes])
    axis.minorticks_off()
    axis.grid(alpha=0.24)


def draw_build(summary, sizes, repeats, output):
    figure, axes = plt.subplots(1, 3, figsize=(11.5, 4.0), sharey=True, layout="constrained")
    for axis, (order, title) in zip(axes, ORDERS.items()):
        draw_lines(axis, summary, sizes, order, "build", 0, 1)
        axis.set_title(title)
        axis.set_xlabel("Студенты, n")
        axis.set_yscale("log")
    axes[0].set_ylabel("Время построения, мс")
    figure.suptitle(f"Построение индексов · медиана из {repeats} повторов")
    figure.legend(*axes[0].get_legend_handles_labels(), loc="outside lower center", ncols=2, frameon=False)
    figure.savefig(output, dpi=160)
    plt.close(figure)


def draw_search(summary, sizes, repeats, output):
    figure, axes = plt.subplots(3, 3, figsize=(11.5, 8.0), sharex=True, sharey="row", layout="constrained")
    for row, (operation, (label, unit, scale)) in enumerate(SEARCHES.items()):
        for column, (order, title) in enumerate(ORDERS.items()):
            axis = axes[row, column]
            draw_lines(axis, summary, sizes, order, operation, 1, scale)
            if row == 0:
                axis.set_title(title)
            if row == len(SEARCHES) - 1:
                axis.set_xlabel("Студенты, n")
            if column == 0:
                axis.set_ylabel(f"{label}\n{unit}")
        maximum = max(values[1] for key, values in summary.items() if key[2] == operation)
        axes[row, 0].set_ylim(0, 1.07 * maximum / scale)
    figure.suptitle(f"Поиск после построения индексов · медиана из {repeats} повторов")
    figure.legend(*axes[0, 0].get_legend_handles_labels(), loc="outside lower center", ncols=2, frameon=False)
    figure.savefig(output, dpi=160)
    plt.close(figure)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    parser.add_argument("--output-dir", type=Path)
    args = parser.parse_args()
    summary, sizes, repeats = read_results(args.csv)
    output_dir = args.output_dir or args.csv.parent
    output_dir.mkdir(parents=True, exist_ok=True)

    with (output_dir / "students_medians.csv").open("w", encoding="utf-8", newline="") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(["n", "order", "operation", "backend", "repeats", "median_total_ms", "median_ns_per_operation"])
        for key, values in summary.items():
            writer.writerow([*key, repeats, *values])

    draw_build(summary, sizes, repeats, output_dir / "build.png")
    draw_search(summary, sizes, repeats, output_dir / "search.png")
    print(f"validated {len(summary) * repeats} measurements and saved plots to {output_dir}")


if __name__ == "__main__":
    main()
