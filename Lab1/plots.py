#!/usr/bin/env python3
"""Строит графики лабораторной работы I (Вероятности) по данным lab.cpp.

Использование:
    python3 Lab1/plots.py [каталог_данных] [каталог_графиков]

По умолчанию читает Lab1/data/*.txt (каталог относительно этого
скрипта) и сохраняет графики в Lab1/plots/*.png.
"""
import os
import sys

import matplotlib

matplotlib.use("Agg")  # безэкранный бэкенд - работает и без дисплея
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402

try:
    SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
    _ARGS = sys.argv[1:]
except NameError:  # Jupyter Notebook: нет __file__, а sys.argv принадлежит ядру
    SCRIPT_DIR = os.getcwd()
    _ARGS = []
DATA_DIR = _ARGS[0] if _ARGS else os.path.join(SCRIPT_DIR, "data")
OUT_DIR = _ARGS[1] if len(_ARGS) > 1 else os.path.join(SCRIPT_DIR, "plots")

# Подписи легенды для строк group=dice100/three6.
SERIES_TITLES = {"plain": "обычный бросок", "penalty": "штраф (min двух)", "bonus": "бонус (max двух)"}
GROUP_TITLES = {
    "hierarchy": "Иерархия классов (задание 1)",
    "dice100": "Dice[1;100] (задание 2)",
    "three6": "ThreeDicePool = 3 x Dice[1;6] (задание 2)",
}


def read_table(filename):
    """Читает пробельно-разделённый .txt, строки с '#' - комментарии."""
    path = os.path.join(DATA_DIR, filename)
    rows = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.split("#", 1)[0].strip()
            if line:
                rows.append(line.split())
    return rows


def save(fig, name):
    path = os.path.join(OUT_DIR, name)
    fig.savefig(path, dpi=150, bbox_inches="tight")
    plt.close(fig)
    print("сохранён", path)


def plot_expectations():
    """Столбцы измеренных E + маркеры теории для трёх групп."""
    grouped = {}
    for group, name, empirical, theory in read_table("expectations.txt"):
        grouped.setdefault(group, []).append((name, float(empirical), float(theory)))

    groups = list(grouped)
    fig, axes = plt.subplots(1, len(groups), figsize=(5.6 * len(groups), 5.2), squeeze=False)
    for ax, group in zip(axes[0], groups):
        items = grouped[group]
        names = [item[0] for item in items]
        empirical = [item[1] for item in items]
        theory = [item[2] for item in items]
        x = np.arange(len(names))

        ax.bar(x, empirical, color="steelblue", label="измерение")
        ax.scatter(x, theory, color="black", s=110, marker="_", linewidths=2.5, label="теория", zorder=5)
        for xi, value in zip(x, empirical):
            ax.text(xi, value, f"{value:.3f}", ha="center", va="bottom", fontsize=8)

        ax.set_xticks(x)
        labels = [SERIES_TITLES.get(name, name) for name in names]
        ax.set_xticklabels(labels, rotation=18, ha="right", fontsize=8)
        ax.set_title(GROUP_TITLES.get(group, group), fontsize=11)
        ax.grid(axis="y", alpha=0.3)
        ax.legend(fontsize=9)
    axes[0][0].set_ylabel("математическое ожидание")
    fig.suptitle("Математические ожидания: измерение и теория", fontsize=13)
    fig.tight_layout()
    save(fig, "expectations.png")


def plot_dice100():
    """Гистограммы вероятностей Dice[1;100]: обычный, штраф, бонус."""
    rows = read_table("dice100.txt")
    values = np.array([int(row[0]) for row in rows])
    series = {
        "plain": np.array([float(row[1]) for row in rows]),
        "penalty": np.array([float(row[2]) for row in rows]),
        "bonus": np.array([float(row[3]) for row in rows]),
    }

    fig, ax = plt.subplots(figsize=(10, 5.5))
    ax.step(values, series["plain"], where="mid", label=SERIES_TITLES["plain"], linewidth=1.8)
    ax.step(values, series["penalty"], where="mid", label=SERIES_TITLES["penalty"], linewidth=1.8)
    ax.step(values, series["bonus"], where="mid", label=SERIES_TITLES["bonus"], linewidth=1.8)
    ax.set_xlabel("значение")
    ax.set_ylabel("вероятность")
    ax.set_title("Dice[1;100]: гистограммы вероятностей")
    ax.grid(alpha=0.3)
    ax.legend()
    save(fig, "dice100_probabilities.png")


def plot_three_dice():
    """Вероятности сумм трёх кубиков [3;18]: три ряда столбцов."""
    rows = read_table("three_dice.txt")
    values = np.array([int(row[0]) for row in rows])
    series = {
        "plain": np.array([float(row[1]) for row in rows]),
        "penalty": np.array([float(row[2]) for row in rows]),
        "bonus": np.array([float(row[3]) for row in rows]),
    }

    x = np.arange(len(values))
    width = 0.27
    fig, ax = plt.subplots(figsize=(10, 5.5))
    ax.bar(x - width, series["plain"], width, label=SERIES_TITLES["plain"], color="steelblue")
    ax.bar(x, series["penalty"], width, label=SERIES_TITLES["penalty"], color="indianred")
    ax.bar(x + width, series["bonus"], width, label=SERIES_TITLES["bonus"], color="seagreen")
    ax.set_xticks(x)
    ax.set_xticklabels(values)
    ax.set_xlabel("сумма значений")
    ax.set_ylabel("вероятность")
    ax.set_title("ThreeDicePool = 3 x Dice[1;6]: гистограммы вероятностей")
    ax.grid(axis="y", alpha=0.3)
    ax.legend()
    save(fig, "three_dice_probabilities.png")


def plot_double_dice():
    """Гистограмма DoubleDice на [2;200] + линия теоретического E."""
    rows = read_table("double_dice.txt")
    values = np.array([int(row[0]) for row in rows])
    probabilities = np.array([float(row[1]) for row in rows])

    # Теоретическое E берём из expectations.txt (строка DoubleDice).
    theory = None
    for group, name, _empirical, row_theory in read_table("expectations.txt"):
        if group == "hierarchy" and name.startswith("DoubleDice"):
            theory = float(row_theory)
            break

    fig, ax = plt.subplots(figsize=(10, 5.5))
    ax.fill_between(values, probabilities, step="mid", alpha=0.65, color="steelblue", label="DoubleDice")
    ax.plot(values, probabilities, color="navy", linewidth=1.0)
    if theory is not None:
        ax.axvline(theory, color="red", linestyle="--", linewidth=1.6,
                   label=f"теория E = {theory:.2f}")
    ax.set_xlabel("значение")
    ax.set_ylabel("вероятность")
    ax.set_title("DoubleDice = PenaltyDice + BonusDice от Dice[1;100]")
    ax.grid(alpha=0.3)
    ax.legend()
    save(fig, "double_dice_probabilities.png")


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    missing = [name for name in ("expectations.txt", "dice100.txt", "three_dice.txt", "double_dice.txt")
               if not os.path.exists(os.path.join(DATA_DIR, name))]
    if missing:
        sys.exit(f"Не найдены данные {missing} в каталоге {DATA_DIR}.\n"
                 f"Сначала запустите программу из lab.cpp - она создаст эти файлы.")
    plot_expectations()
    plot_dice100()
    plot_three_dice()
    plot_double_dice()
    print(f"Графики сохранены в {OUT_DIR}")


if __name__ == "__main__":
    main()
