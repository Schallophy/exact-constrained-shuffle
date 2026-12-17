#!/usr/bin/env python3
"""Generate the README/docs SVG assets (no third-party libraries).

Usage: python3 scripts/make_assets.py
Reads bench/results.json for the benchmark chart.
"""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS = os.path.join(ROOT, "assets")
os.makedirs(ASSETS, exist_ok=True)

SANS = "system-ui, -apple-system, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif"
MONO = "ui-monospace, SFMono-Regular, Menlo, Consolas, 'DejaVu Sans Mono', monospace"

COLORS = ["#60a5fa", "#f59e0b", "#34d399", "#fb7185", "#a78bfa", "#22d3ee", "#f97316", "#a3e635"]


def esc(s):
    return (s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
             .replace('"', "&quot;"))


def write(name, svg):
    path = os.path.join(ASSETS, name)
    with open(path, "w") as f:
        f.write(svg)
    print("wrote", path)


def token_row(x0, y, cats, size=34, gap=8):
    out = []
    for i, c in enumerate(cats):
        x = x0 + i * (size + gap)
        out.append(f'<rect x="{x}" y="{y}" width="{size}" height="{size}" rx="8" fill="{COLORS[c % len(COLORS)]}" opacity="0.95"/>')
        out.append(f'<text x="{x + size/2}" y="{y + size/2 + 5}" text-anchor="middle" font-family="{MONO}" font-size="15" font-weight="700" fill="#0b1220">{c}</text>')
    return "\n".join(out)


# ---------------------------------------------------------------- banner

def make_banner():
    w, h = 1280, 360
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="Exact Constrained Shuffle: exact uniform sampling of permutations where neighbours never repeat">
  <defs>
    <linearGradient id="bg" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#0b1220"/><stop offset="0.55" stop-color="#101a30"/><stop offset="1" stop-color="#0d2233"/>
    </linearGradient>
    <radialGradient id="glow" cx="0.85" cy="0.2" r="0.7">
      <stop offset="0" stop-color="#38bdf8" stop-opacity="0.22"/><stop offset="1" stop-color="#38bdf8" stop-opacity="0"/>
    </radialGradient>
  </defs>
  <rect width="{w}" height="{h}" fill="url(#bg)"/>
  <rect width="{w}" height="{h}" fill="url(#glow)"/>
  <g opacity="0.06" stroke="#93c5fd" stroke-width="1">
    {''.join(f'<line x1="{x}" y1="0" x2="{x}" y2="{h}"/>' for x in range(0, w, 40))}
    {''.join(f'<line x1="0" y1="{y}" x2="{w}" y2="{y}"/>' for y in range(0, h, 40))}
  </g>
  <rect x="56" y="48" width="292" height="30" rx="15" fill="#38bdf8" fill-opacity="0.12" stroke="#38bdf8" stroke-opacity="0.45"/>
  <text x="202" y="68" text-anchor="middle" font-family="{MONO}" font-size="14" fill="#7dd3fc" letter-spacing="1.5">EXACT · UNIFORM · NO RETRIES</text>
  <text x="56" y="156" font-family="{SANS}" font-size="62" font-weight="800" fill="#f8fafc">Exact Constrained Shuffle</text>
  <text x="58" y="200" font-family="{SANS}" font-size="23" fill="#cbd5e1">Shuffle without repeats — uniformly, exactly, every time.</text>
  <text x="58" y="238" font-family="{SANS}" font-size="17" fill="#94a3b8">Playlists with no same artist twice · experiment trials with run caps · A/B orders · game content</text>
  <rect x="56" y="270" width="820" height="42" rx="10" fill="#0f172a" stroke="#1e293b"/>
  <text x="74" y="297" font-family="{MONO}" font-size="17" fill="#a5f3fc">A(n) = ( Σ_J J! · [x^J] ∏_i T^(n_i, r_i)(x) ) / ∏_i n_i!</text>
  <g transform="translate(900, 66) rotate(-6)">
    {token_row(0, 0, [0, 1, 0, 2, 1, 3, 0, 4, 2], 32, 8)}
  </g>
  <g transform="translate(930, 150) rotate(4)">
    {token_row(0, 0, [1, 2, 4, 2, 0, 3, 1, 3, 4], 32, 8)}
  </g>
  <g transform="translate(880, 234) rotate(-3)">
    {token_row(0, 0, [2, 0, 3, 1, 0, 4, 2, 4, 1, 2], 32, 8)}
  </g>
  <text x="1224" y="336" text-anchor="end" font-family="{MONO}" font-size="14" fill="#64748b">Python · Go · C++ · C · zero-dependency BigInt</text>
</svg>
'''
    write("banner.svg", svg)


# ---------------------------------------------------------------- social preview

def make_social():
    w, h = 1280, 640
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="Exact Constrained Shuffle — exact uniform constrained shuffle library">
  <defs>
    <linearGradient id="bg2" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#070d18"/><stop offset="0.6" stop-color="#0e1a2f"/><stop offset="1" stop-color="#0c2a3b"/>
    </linearGradient>
  </defs>
  <rect width="{w}" height="{h}" fill="url(#bg2)"/>
  <g opacity="0.05" stroke="#93c5fd" stroke-width="1">
    {''.join(f'<line x1="{x}" y1="0" x2="{x}" y2="{h}"/>' for x in range(0, w, 48))}
    {''.join(f'<line x1="0" y1="{y}" x2="{w}" y2="{y}"/>' for y in range(0, h, 48))}
  </g>
  <rect x="80" y="72" width="322" height="34" rx="17" fill="#38bdf8" fill-opacity="0.12" stroke="#38bdf8" stroke-opacity="0.5"/>
  <text x="241" y="95" text-anchor="middle" font-family="{MONO}" font-size="15" fill="#7dd3fc" letter-spacing="2">EXACT · UNIFORM · NO RETRIES</text>
  <text x="80" y="196" font-family="{SANS}" font-size="76" font-weight="800" fill="#f8fafc">Exact Constrained</text>
  <text x="80" y="276" font-family="{SANS}" font-size="76" font-weight="800" fill="#38bdf8">Shuffle</text>
  <text x="82" y="334" font-family="{SANS}" font-size="25" fill="#e2e8f0">Uniform random permutations without repeating neighbours.</text>
  <text x="82" y="372" font-family="{SANS}" font-size="20" fill="#94a3b8">Playlists · psychology &amp; clinical trials · A/B tests · game content</text>
  <rect x="80" y="420" width="270" height="46" rx="10" fill="#0f172a" stroke="#334155"/>
  <text x="215" y="450" text-anchor="middle" font-family="{MONO}" font-size="17" fill="#a5f3fc">exact · O(N³) · big-int</text>
  <rect x="366" y="420" width="238" height="46" rx="10" fill="#0f172a" stroke="#334155"/>
  <text x="485" y="450" text-anchor="middle" font-family="{MONO}" font-size="17" fill="#a5f3fc">4 languages · tested</text>
  <rect x="620" y="420" width="222" height="46" rx="10" fill="#0f172a" stroke="#334155"/>
  <text x="731" y="450" text-anchor="middle" font-family="{MONO}" font-size="17" fill="#a5f3fc">no dependencies</text>
  <text x="82" y="540" font-family="{MONO}" font-size="19" fill="#7dd3fc">$ ecs shuffle --counts 6,6,6,6,6 --seed 1</text>
  <text x="82" y="572" font-family="{MONO}" font-size="19" fill="#cbd5e1">1 4 2 3 1 0 4 3 2 0 4 1 2 0 3 1 4 2 4 0 3 1 2 3 2 1 0 3 4 0</text>
  <g transform="translate(852, 108)">
    {token_row(0, 0, [0, 1, 0, 2, 1], 40, 10)}
    {token_row(0, 56, [3, 0, 4, 2, 1], 40, 10)}
    {token_row(0, 112, [2, 4, 0, 3, 1], 40, 10)}
    {token_row(0, 168, [4, 2, 1, 3, 0], 40, 10)}
  </g>
  <text x="{w - 80}" y="{h - 44}" text-anchor="end" font-family="{MONO}" font-size="18" fill="#64748b">github.com/Schallophy/exact-constrained-shuffle</text>
</svg>
'''
    write("social-preview.svg", svg)


# ---------------------------------------------------------------- terminal

def make_terminal():
    w, h = 1040, 470
    lines = [
        ("$ ecs shuffle --counts 6,6,6,6,6 --seed 1", "cmd"),
        ("1 4 2 3 1 0 4 3 2 0 4 1 2 0 3 1 4 2 4 0 3 1 2 3 2 1 0 3 4 0", "out"),
        ("", "out"),
        ("$ ecs shuffle --counts 10,10,10,10,10 --caps 2,2,2,2,2 --prev 0 --run 1 --seed 7", "cmd"),
        ("4 1 1 0 1 2 3 2 3 1 2 0 2 3 1 0 3 0 1 4 3 2 4 1 4 2 1 0 1 0 4 3 3 1 3 0", "out"),
        ("4 2 2 4 3 0 0 2 4 0 4 4 2 3", "out"),
        ("", "out"),
        ("$ ecs count --counts 7,3,3", "cmd"),
        ("20", "out"),
        ("", "out"),
        ("$ ecs unrank --counts 2,2,1 --rank 0", "cmd"),
        ("0 1 0 1 2", "out"),
        ("", "out"),
        ("$ ecs shuffle --counts 10,10,10,10,10,10,10,10,10,10 --seed 3", "cmd"),
        ("6 3 7 9 2 7 0 1 7 5 8 1 4 5 3 9 8 9 0 7 9 6 2 0 4 5 8 4 2 1 4 ...   # 100 items, 9.5 ms", "out"),
    ]
    rows = []
    y = 86
    for text, kind in lines:
        if text.startswith("$ "):
            color = "#7dd3fc"
        elif text.startswith("#") or "..." in text:
            color = "#94a3b8"
            y += 0
        else:
            color = "#e2e8f0"
        if text == "":
            y += 14
            continue
        safe = esc(text)
        if "  # " in safe:
            main, comment = safe.split("  # ", 1)
            rows.append(f'<text x="34" y="{y}" font-family="{MONO}" font-size="16" fill="{color}">{main}<tspan fill="#64748b">  # {comment}</tspan></text>')
        else:
            rows.append(f'<text x="34" y="{y}" font-family="{MONO}" font-size="16" fill="{color}">{safe}</text>')
        y += 24
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="Terminal demo of the ecs command-line tool">
  <rect x="1" y="1" width="{w - 2}" height="{h - 2}" rx="14" fill="#0b1020" stroke="#1e293b" stroke-width="2"/>
  <rect x="1" y="1" width="{w - 2}" height="40" rx="14" fill="#111827"/>
  <rect x="1" y="27" width="{w - 2}" height="14" fill="#111827"/>
  <circle cx="26" cy="21" r="7" fill="#f87171"/><circle cx="50" cy="21" r="7" fill="#fbbf24"/><circle cx="74" cy="21" r="7" fill="#34d399"/>
  <text x="{w / 2}" y="27" text-anchor="middle" font-family="{MONO}" font-size="14" fill="#94a3b8">exact-constrained-shuffle — ./ecs (Go / C++ / C binaries share this CLI)</text>
  {chr(10).join(rows)}
</svg>
'''
    write("terminal.svg", svg)


# ---------------------------------------------------------------- pipeline

def make_pipeline():
    w, h = 1120, 430
    boxes = [
        (30, 60, "1 · Content + caps", ["counts n = (n₁ … n_k)", "run caps r = (r₁ … r_k)", "optional prev category p, run ℓ"]),
        (300, 60, "2 · Completion oracle", ["block polynomials T^(s,r)", "Q = ∏ T^(n_i,r_i)", "A(n) = Σ J!·[x^J]Q / ∏ n_i!"]),
        (590, 60, "3 · Candidate weights", ["one chain per (count, cap):", "W_c(s) → R_c(s)", "w_c = Σ R_c(m_c − j)"]),
        (870, 60, "4 · Sample & update", ["draw c ∝ w_c (exact ints)", "Q ← (Q / T_c) · T_c′", "repeat N times"]),
    ]
    parts = []
    for x, y, title, lines in boxes:
        bw, bh = 220, 122
        parts.append(f'<rect x="{x}" y="{y}" width="{bw}" height="{bh}" rx="14" fill="#0f1a2e" stroke="#334155"/>')
        parts.append(f'<text x="{x + 14}" y="{y + 28}" font-family="{SANS}" font-size="16" font-weight="700" fill="#7dd3fc">{esc(title)}</text>')
        for i, ln in enumerate(lines):
            parts.append(f'<text x="{x + 14}" y="{y + 56 + i * 22}" font-family="{MONO}" font-size="13" fill="#cbd5e1">{esc(ln)}</text>')
    arrows = []
    for x in (250, 520, 810):
        arrows.append(f'<line x1="{x}" y1="121" x2="{x + 46}" y2="121" stroke="#38bdf8" stroke-width="2.5" marker-end="url(#arr)"/>')
    # loop back arrow from box 4 bottom to box 3 bottom
    arrows.append('<path d="M 980 182 L 980 250 Q 980 268 962 268 L 730 268 Q 712 268 712 250 L 712 196" fill="none" stroke="#f59e0b" stroke-width="2.5" stroke-dasharray="7 6" marker-end="url(#arr2)"/>')
    bg = f'''<defs>
    <marker id="arr" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto"><path d="M0,0 L10,5 L0,10 z" fill="#38bdf8"/></marker>
    <marker id="arr2" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto"><path d="M0,0 L10,5 L0,10 z" fill="#f59e0b"/></marker>
  </defs>'''
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="ECS pipeline: content and caps, completion oracle, candidate weights, sample and update">
  <rect width="{w}" height="{h}" rx="16" fill="#0b1220"/>
  {bg}
  <text x="30" y="34" font-family="{SANS}" font-size="20" font-weight="700" fill="#f8fafc">One sampling step (repeated N times)</text>
  {''.join(parts)}
  {''.join(arrows)}
  <text x="846" y="292" font-family="{SANS}" font-size="14" fill="#fbbf24">next step: counts changed, same machinery</text>
  <text x="30" y="352" font-family="{SANS}" font-size="15" fill="#94a3b8">Exact integer weights at every step  →  conditional probability = completions starting with c / completions of the state  →  uniform over all valid words.</text>
  <text x="30" y="382" font-family="{SANS}" font-size="15" fill="#94a3b8">Never retries, never backtracks, never paints itself into a corner; infeasible inputs are detected up front (A(n) = 0).</text>
</svg>
'''
    write("pipeline.svg", svg)


# ---------------------------------------------------------------- benchmark chart

def make_benchmark():
    path = os.path.join(ROOT, "bench", "results.json")
    if not os.path.exists(path):
        print("bench/results.json missing; skipping benchmark.svg")
        return
    data = json.load(open(path))
    rows = {r["name"]: r for r in data["instances"]}
    names = [n for n in ["6x10", "10x10 cap1", "10x10 cap2", "1..15", "1..25"] if n in rows]
    series = [("Python", "python_cold", "#f59e0b"), ("Go", "go_cold", "#38bdf8"), ("C++", "cpp_cold", "#818cf8"), ("C", "c_cold", "#34d399")]
    import math
    lo, hi = -0.5, 3.7  # log10 ms range: 0.3 ms .. 5000 ms
    left, right = 250, 900
    top, row_h, bar_h, gap = 96, 86, 14, 4

    def xpos(ms):
        t = (math.log10(max(ms, 0.31)) - lo) / (hi - lo)
        return left + t * (right - left)

    w = 1060
    h = top + len(names) * row_h + 76
    parts = [f'<rect width="{w}" height="{h}" rx="16" fill="#0b1220"/>']
    parts.append(f'<text x="28" y="40" font-family="{SANS}" font-size="22" font-weight="700" fill="#f8fafc">Single full shuffle — cold caches, lower is better (log scale)</text>')
    parts.append(f'<text x="28" y="66" font-family="{SANS}" font-size="14" fill="#94a3b8">Median of 3 interleaved rounds; each run is the median of 3 shuffles. Same machine, single thread. Reproduce: python3 bench/run_all.py</text>')
    # grid + ticks
    for ms in (1, 10, 100, 1000):
        x = xpos(ms)
        parts.append(f'<line x1="{x:.1f}" y1="{top - 10}" x2="{x:.1f}" y2="{h - 46}" stroke="#1e293b" stroke-width="1"/>')
        parts.append(f'<text x="{x:.1f}" y="{h - 26}" text-anchor="middle" font-family="{MONO}" font-size="13" fill="#64748b">{ms} ms</text>')
    for gi, name in enumerate(names):
        y0 = top + gi * row_h
        r = rows[name]
        label = f"{name}  (N={r['N']}{', caps=' + str(r['caps']) if r['caps'] != 1 else ''})"
        parts.append(f'<text x="28" y="{y0 + 36}" font-family="{SANS}" font-size="16" font-weight="600" fill="#e2e8f0">{esc(label)}</text>')
        for si, (sname, key, col) in enumerate(series):
            y = y0 + 8 + si * (bar_h + gap)
            val = r[key]
            x2 = xpos(val)
            parts.append(f'<rect x="{left}" y="{y}" width="{max(x2 - left, 2):.1f}" height="{bar_h}" rx="4" fill="{col}" fill-opacity="0.92"/>')
            parts.append(f'<text x="{left + max(x2 - left, 2) + 6:.1f}" y="{y + 11.5}" font-family="{MONO}" font-size="12" fill="#cbd5e1">{val:.1f} ms</text>')
    # legend
    lx = 28
    for sname, key, col in series:
        parts.append(f'<rect x="{lx}" y="{h - 26}" width="12" height="12" rx="3" fill="{col}"/>')
        parts.append(f'<text x="{lx + 18}" y="{h - 15}" font-family="{SANS}" font-size="14" fill="#cbd5e1">{sname}</text>')
        lx += 92
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="Benchmark chart: Python vs Go vs C++ vs C">' + "".join(parts) + "</svg>\n"
    write("benchmark.svg", svg)


# ---------------------------------------------------------------- bias chart

def make_bias():
    # numbers from python/bench_ecs.py (20,000 simulations per cell)
    dead = [
        ("(2,1,1)", 33.7, 16.5), ("(3,2,2)", 36.9, 18.9), ("(2,2,1,1)", 19.3, 8.2),
        ("(4,3,2)", 47.5, 26.8), ("5×6", 47.4, 15.8), ("10×10", 54.1, 9.6),
    ]
    tv = [("(2,1,1)", 0.161, 0.061), ("(3,2,2)", 0.228, 0.093), ("(2,2,1,1)", 0.275, 0.077), ("(4,3,2)", 0.358, 0.122)]
    w, h = 1120, 400
    p = [f'<rect width="{w}" height="{h}" rx="16" fill="#0b1220"/>']
    p.append(f'<text x="28" y="38" font-family="{SANS}" font-size="21" font-weight="700" fill="#f8fafc">Why not greedy? Dead ends and bias (ECS: 0% dead ends, 0 bias)</text>')
    # panel 1: dead-end %
    x0, y0, pw, ph = 40, 78, 520, 250
    p.append(f'<text x="{x0}" y="{y0}" font-family="{SANS}" font-size="15" fill="#cbd5e1">Dead-end rate of greedy shuffles (%)</text>')
    n = len(dead)
    gw = pw / n
    for i, (lab, a, b) in enumerate(dead):
        bx = x0 + i * gw + 16
        ha, hb = a / 60 * ph, b / 60 * ph
        p.append(f'<rect x="{bx}" y="{y0 + 18 + ph - ha:.1f}" width="22" height="{ha:.1f}" rx="3" fill="#fb7185"/>')
        p.append(f'<rect x="{bx + 26}" y="{y0 + 18 + ph - hb:.1f}" width="22" height="{hb:.1f}" rx="3" fill="#fdba74"/>')
        p.append(f'<text x="{bx + 24}" y="{y0 + 18 + ph + 18}" text-anchor="middle" font-family="{MONO}" font-size="12" fill="#94a3b8">{esc(lab)}</text>')
        p.append(f'<text x="{bx + 11}" y="{y0 + 12 + ph - ha:.1f}" text-anchor="middle" font-family="{MONO}" font-size="11" fill="#cbd5e1">{a:.1f}</text>')
        p.append(f'<text x="{bx + 37}" y="{y0 + 12 + ph - hb:.1f}" text-anchor="middle" font-family="{MONO}" font-size="11" fill="#cbd5e1">{b:.1f}</text>')
    p.append(f'<line x1="{x0}" y1="{y0 + 18 + ph}" x2="{x0 + pw}" y2="{y0 + 18 + ph}" stroke="#334155"/>')
    # panel 2: TV bias
    x1 = 600
    p.append(f'<text x="{x1}" y="{y0}" font-family="{SANS}" font-size="15" fill="#cbd5e1">Bias: total variation distance from uniform</text>')
    n2 = len(tv)
    gw2 = pw / n2
    for i, (lab, a, b) in enumerate(tv):
        bx = x1 + i * gw2 + 24
        ha, hb = a / 0.45 * ph, b / 0.45 * ph
        p.append(f'<rect x="{bx}" y="{y0 + 18 + ph - ha:.1f}" width="28" height="{ha:.1f}" rx="3" fill="#fb7185"/>')
        p.append(f'<rect x="{bx + 32}" y="{y0 + 18 + ph - hb:.1f}" width="28" height="{hb:.1f}" rx="3" fill="#fdba74"/>')
        p.append(f'<text x="{bx + 30}" y="{y0 + 18 + ph + 18}" text-anchor="middle" font-family="{MONO}" font-size="12" fill="#94a3b8">{esc(lab)}</text>')
        p.append(f'<text x="{bx + 14}" y="{y0 + 12 + ph - ha:.1f}" text-anchor="middle" font-family="{MONO}" font-size="11" fill="#cbd5e1">{a:.2f}</text>')
        p.append(f'<text x="{bx + 46}" y="{y0 + 12 + ph - hb:.1f}" text-anchor="middle" font-family="{MONO}" font-size="11" fill="#cbd5e1">{b:.2f}</text>')
    p.append(f'<line x1="{x1}" y1="{y0 + 18 + ph}" x2="{x1 + pw}" y2="{y0 + 18 + ph}" stroke="#334155"/>')
    p.append(f'<rect x="40" y="{h - 34}" width="12" height="12" rx="3" fill="#fb7185"/><text x="58" y="{h - 23}" font-family="{SANS}" font-size="13" fill="#cbd5e1">greedy: uniform among allowed</text>')
    p.append(f'<rect x="290" y="{h - 34}" width="12" height="12" rx="3" fill="#fdba74"/><text x="308" y="{h - 23}" font-family="{SANS}" font-size="13" fill="#cbd5e1">greedy: proportional to remaining count</text>')
    p.append(f'<rect x="610" y="{h - 34}" width="12" height="12" rx="3" fill="#34d399"/><text x="628" y="{h - 23}" font-family="{SANS}" font-size="13" fill="#cbd5e1">ECS: always succeeds, exact uniform</text>')
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="Greedy baselines: dead-end rates and bias compared to ECS">' + "".join(p) + "</svg>\n"
    write("bias.svg", svg)


if __name__ == "__main__":
    make_banner()
    make_social()
    make_terminal()
    make_pipeline()
    make_benchmark()
    make_bias()
