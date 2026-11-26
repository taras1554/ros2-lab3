#!/usr/bin/env python3
"""Скрипт побудови графіків перехідних процесів із CSV-файлів вузла p_controller_sim."""
import csv
import matplotlib.pyplot as plt


def load_csv(path):
    t, x, v = [], [], []
    with open(path, 'r', encoding='utf-8') as f:
        for row in csv.DictReader(f):
            t.append(float(row['t']))
            x.append(float(row['x']))
            v.append(float(row['v']))
    return t, x, v


if __name__ == '__main__':
    cases = [
        ('zero_delay.csv', 'Без затримок (0/0 мс)'),
        ('delayed.csv', 'Із затримками (100/50 мс)'),
        ('compensated.csv', 'З предиктором (100/50 мс)'),
    ]
    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(8, 6), sharex=True)
    for fname, label in cases:
        t, x, v = load_csv(fname)
        ax1.plot(t, x, label=label, linewidth=2)
        ax2.plot(t, v, label=label, linewidth=2)
    ax1.axhline(0.05, color='black', linestyle='--', linewidth=1, label='Ціль x_target = 0.05 рад')
    ax1.set_ylabel('Положення x, рад')
    ax1.legend()
    ax1.grid(True, alpha=0.3)
    ax2.set_xlabel('Час t, с')
    ax2.set_ylabel('Швидкість v, рад/с')
    ax2.grid(True, alpha=0.3)
    plt.tight_layout()
    plt.savefig('lab3_plots.png', dpi=200)
    print('Збережено lab3_plots.png')
