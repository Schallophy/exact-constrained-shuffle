# Launch kit — GitHub packaging, SEO and announcement drafts

This repository is prepared to be published as a standalone open-source project. Nothing has
been pushed anywhere yet.

## 1. Repository settings

**Name**: `exact-constrained-shuffle`

**About / description** (GitHub limits this to 350 characters; the first ~120 show in search):

> Exact uniform shuffle without repeats: exact sampling of run-capped permutations for playlists
> (no same artist twice), experiment trials (no more than N in a row), A/B orders and games.
> Python · Go · C++ · C, zero dependencies, verified against brute force.

**Topics** (GitHub "Topics" field, 20 max — copy-paste list):

```
shuffle  constrained-shuffle  uniform-sampling  playlist  playlist-shuffle  spotify  no-repeat
randomization  experimental-design  stimulus-order  smirnov-words  multiset-permutations
exact-sampling  combinatorics  combinatorial-generation  algorithm  bigint  python  golang  cpp
```

**Website**: leave empty or point to the docs folder until a post exists.

**Social preview**: upload `assets/social-preview.png` (1280×640, generated from
`assets/social-preview.svg`). Settings → General → Social preview.

**Release**: create tag `v0.1.0` and use the `CHANGELOG.md` 0.1.0 section as release notes
(also copy the benchmark table and the banner image). Attach nothing else — the value is source.

**Pin the repository** on the profile and fill the "Releases", "Packages" tabs via tags only.

## 2. SEO / search optimisation

GitHub search ranks on repository name, description, topics, and README text (README is also
what external search engines index). The README and docs are written to cover the following query
clusters naturally:

| Cluster | Example queries | Where it is covered |
|---|---|---|
| Playlist shuffle | "shuffle playlist no same artist twice in a row", "spotify shuffle no repeated artist algorithm", "shuffle songs without consecutive artists" | H1 tagline, use-case table, FAQ #1, `python/ecs.py`, `docs/algorithm.md` |
| Constrained randomization | "randomize trials without repeating condition", "no more than two consecutive same condition", "stimulus order randomization no repeats", "constrained randomization uniform" | Use-case table, FAQ #4, chi-square tests, `docs/benchmarks.md` |
| Uniform sampling theory | "uniform random Smirnov word", "uniform shuffle no adjacent equal", "random multiset permutation forbidden adjacencies", "exact uniform sampler" | "How it works", `docs/algorithm.md`, `docs/novelty.md` |
| Comparison keywords | "shuffle without repeats algorithm", "rejection sampling shuffle no repeats", "greedy shuffle biased", "playlist shuffle algorithm uniform" | "Why not just retry?" callout, FAQ #2–3, `assets/bias.svg`, `docs/benchmarks.md` |
| Implementation languages | "exact constrained shuffle C", "playlist shuffle Go library", "uniform shuffle C++ header only", "shuffle algorithm Python no dependencies" | API table, quick starts, badges, per-language directories |
| Reproducibility | "unrank constrained permutation", "seeded constrained shuffle", "auditable randomization" | FAQ #6, `unrank` API, `--seed` |

Rules applied throughout: keywords appear in the H1, the first 100 words, section headings, image
alt text, `CITATION.cff`, `pyproject.toml`, `go.mod`, and the docs titles. All images have
descriptive `alt` text. Long-tail questions are answered verbatim in the FAQ.

## 3. Publish checklist

```sh
cd ~/projects/exact-constrained-shuffle
git log --oneline | head        # initial commit already made locally
gh repo create Schallophy/exact-constrained-shuffle --public --source=. --remote=origin --push
gh repo edit --add-topic shuffle,constrained-shuffle,uniform-sampling,playlist,no-repeat,randomization,experimental-design,smirnov-words,multiset-permutations,algorithm,python,golang,cpp,c
gh repo edit --description "Exact uniform shuffle without repeats: ..." # paste About text above
```

Then: upload `assets/social-preview.png`, create release `v0.1.0`, pin the repo. Double-check the
CI badge renders (GitHub Actions must run once).

## 4. Announcement drafts

### English — Show HN

**Title**: Show HN: Exact Constrained Shuffle – uniform no-repeat shuffle without retries

**Body**:
> I needed to shuffle a playlist so the same artist never plays twice in a row, uniformly over
> all valid orders. Retry-until-valid blew up (6e13 expected retries on a tight 49-item case) and
> greedy shuffles got stuck 8–56% of the time and were biased when they did not.
>
> Exact Constrained Shuffle counts valid completions with a block-polynomial
> inclusion–exclusion formula (integer only, no floats) and samples one item at a time with exact
> weights. It also handles "at most r in a row" caps, continuing from the current track, and
> deterministic unranking for reproducible randomization.
>
> I wrote it in Python, Go, C++20 and C11 (native versions have zero dependencies), verified all
> four against brute force and each other, and benchmarked it against the closest prior exact
> sampler (a 2023 histogram-DP answer that explodes when counts are distinct). On 10 artists × 10
> tracks it takes 8–10 ms native vs 26.5 s for the prior sampler; 325 items take 0.8 s in Go.
>
> Repo: https://github.com/Schallophy/exact-constrained-shuffle — feedback welcome, especially on
> the algorithm notes and the missing constraints (partial playlists, distance > 1).

### English — Reddit (r/algorithms, r/programming)

**Title**: I made an exact uniform constrained shuffle (no same category twice in a row) — no retries, no bias, O(N³) integer ops

Body: short version of the HN post; include `assets/bias.svg` and the benchmark table; ask for
feedback on novelty/prior art.

### 中文 — V2EX / 知乎 / 即刻

**标题**：精确约束洗牌：同类不相邻的均匀随机排列，不重试、不卡死、无偏差

**正文**：
> 打乱歌单时「同一歌手不连播」、做实验时「同一条件不连续超过 2 次」，现有做法要么随机洗牌
> 不合法就重来（紧实例平均要重试 6×10¹³ 次），要么贪心选但 8–56% 概率卡死、成功了分布也有偏。
>
> 我写了一个精确均匀的采样算法 ECS：用 Smirnov 词/容斥的块多项式公式做精确大整数补全计数，
> 逐位条件采样，支持按类别连续段上限、从当前曲目续接、确定性 unrank。带 Python、Go、C++20、
> C11 四个实现（原生版本零第三方依赖），和暴力枚举/卡方/互相差分对拍都过了。
>
> 10 个歌手各 10 首：原生 8–10 ms（Python 47 ms），325 项 0.83 s（Go）。仓库里有完整推导、
> 性能对比和查新说明：https://github.com/Schallophy/exact-constrained-shuffle
>
> 想听大家的意见：这个组合算不算新？还缺哪些约束（部分洗牌、间隔 >1、加权）？

### X / Bluesky (short)

> Exact Constrained Shuffle: uniform random permutations where neighbours never repeat.
> Playlists (no same artist twice), trials (no more than 2 in a row), caps + continuation,
> exact integer weights, no retries. Python · Go · C++ · C, zero deps.
> https://github.com/Schallophy/exact-constrained-shuffle

## 5. SEO keyword appendix

Primary: `shuffle without repeats`, `constrained shuffle`, `exact constrained shuffle`,
`uniform constrained shuffle`, `no same artist twice in a row`, `playlist shuffle algorithm`,
`randomize trials no consecutive repeats`, `Smirnov words sampling`.

Secondary: `run capped permutations`, `multiset permutations no adjacent equal`, `uniform random
permutation fixed counts`, `rejection sampling alternative`, `greedy shuffle bias`, `exact
sampler`, `lexicographic unrank permutations`, `experiment randomization balanced`, `stimulus
order randomization`, `BigInt Knuth Algorithm D`, `zero dependency C shuffle library`.

Language/long-tail: `精确约束洗牌`, `歌单 不连播 算法`, `同类不相邻 随机排列`, `实验试次 随机化 不连续`,
`均匀随机 排列 固定数量`, `随机洗牌 不重复 相邻`.