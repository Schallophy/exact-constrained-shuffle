<p align="center">
  <img src="assets/banner.svg" alt="Exact Constrained Shuffle——同类不相邻的精确均匀随机排列" width="100%">
</p>

<p align="center">
  <a href="https://github.com/Schallophy/exact-constrained-shuffle/actions/workflows/ci.yml"><img src="https://github.com/Schallophy/exact-constrained-shuffle/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-22c55e.svg" alt="License: MIT"></a>
  <img src="https://img.shields.io/badge/Python-3.9%2B-3776AB.svg" alt="Python 3.9+">
  <img src="https://img.shields.io/badge/Go-1.22%2B-00ADD8.svg" alt="Go 1.22+">
  <img src="https://img.shields.io/badge/C%2B%2B20-zero%20deps-00599C.svg" alt="C++20">
  <img src="https://img.shields.io/badge/C11-portable%20%C2%B7%20no%20deps-A8B9CC.svg" alt="C11">
  <img src="https://img.shields.io/badge/PRs-welcome-brightgreen.svg" alt="PRs welcome">
</p>

<h1 align="center">精确约束洗牌 · Exact Constrained Shuffle（ECS）</h1>

<p align="center">
  <b>同类不相邻的洗牌——精确、均匀、永远有效。</b><br>
  同一歌手不连播、同一实验条件不连续出现三次、没有重试循环、没有偏差、没有死路、没有浮点。
</p>

<p align="center">
  <a href="#快速开始">快速开始</a> ·
  <a href="#性能">性能</a> ·
  <a href="#算法原理">算法原理</a> ·
  <a href="#常见问题">常见问题</a> ·
  <a href="README.md">English README</a>
</p>

---

**精确约束洗牌（ECS）** 从「同类不相邻（或第 i 类连续出现不超过 r_i 次）」的所有排列中**精确均匀**地随机抽取一个。它解决的是「洗到看起来没问题为止」解决不了的真实问题：

| 场景 | 约束 |
|---|---|
| 🎵 **歌单** | 同一歌手不连播；可以从当前正在播放的曲目接着洗，约束继续成立 |
| 🧪 **实验与试次顺序** | 固定各条件的试次数量，随机化顺序并要求「同一条件不连续超过 2 次」（心理学、神经科学、临床试验、A/B） |
| 🎮 **游戏与内容节奏** | 类别/题型交错分布、不扎堆，且在全部合法序列上均匀 |
| 📚 **学习与排程** | 在精确计数下交错不同题型或主题 |

> **为什么不重试？** 拒绝采样在一个只有 49 项的紧实例上平均要洗 **6×10¹³** 次；贪心洗牌在 **8–56%** 的运行中走进死路，即使重来直到成功，分布仍然有偏（TV 偏差最高 0.36）；MCMC 修补只是近似。ECS 用**精确的补全计数**逐位采样，概率全部是精确整数——不重试、不回退、不会走进死路。

<p align="center">
  <img src="assets/bias.svg" alt="贪心基线的死路率与均匀性偏差对比" width="100%">
</p>

## 目录

- [快速开始](#快速开始)
- [性能](#性能)
- [算法原理](#算法原理)
- [验证](#验证)
- [API 一览](#api-一览)
- [常见问题](#常见问题)
- [路线图与边界](#路线图与边界)
- [文档](#文档)
- [引用](#引用)
- [参与贡献](#参与贡献)

## 快速开始

<p align="center">
  <img src="assets/terminal.svg" alt="终端演示：ecs count、ecs shuffle、ecs unrank" width="100%">
</p>

三个原生版本共用同一个命令行 `ecs`：

```sh
git clone https://github.com/Schallophy/exact-constrained-shuffle
cd exact-constrained-shuffle

# Go（仅标准库）
cd go && go build -o ecs ./cmd/ecs

# C++20（零第三方依赖）
cd cpp && make

# C11（可移植 ISO C，零第三方依赖）
cd c && make
```

运行：

```sh
./ecs count   --counts 7,3,3                       # 20 个合法类别词
./ecs shuffle --counts 6,6,6,6,6 --seed 1          # 5 个歌手各 6 首，同类不相邻
./ecs shuffle --counts 10,10,10,10,10 --caps 2,2,2,2,2 --prev 0 --run 1   # 最多连续 2 个 + 续接
./ecs unrank  --counts 2,2,1 --rank 0              # 0 1 0 1 2（字典序第 0 个合法词）
```

Python 参考实现（只用标准库，无需安装）：

```python
from ecs import exact_shuffle, assign_tracks, unrank, count_valid

word = exact_shuffle([6, 6, 6, 6, 6])                  # 5 个歌手各 6 首；返回类别序列
tracks = [[f"歌手{i}-曲目{j}" for j in range(6)] for i in range(5)]
playlist = assign_tracks(word, tracks)                 # 填入具体曲目；所有合法曲目排列等概率

count_valid([2, 2, 1])                                 # 12 个合法类别词
unrank([2, 2, 1], rank=0)                              # [0, 1, 0, 1, 2]
```

```sh
cd python && python3 test_ecs.py                       # 穷举 + 卡方检验
```

## 性能

单次完整洗牌耗时（冷缓存，3 轮交替运行取中位、每轮 3 次取中位；Apple Silicon arm64 单线程；Go 1.26 / Apple clang / C11 `-O3`）。方法学与热缓存数据见 [docs/benchmarks.md](docs/benchmarks.md)。

| 实例 | N | caps | Python | Go | C++ | C |
|---|---:|---:|---:|---:|---:|---:|
| 6 类 × 5 | 30 | 1 | 2.2 ms | 0.30 ms | 0.40 ms | 0.30 ms |
| 10 类 × 6 | 60 | 1 | 9.9 ms | 1.40 ms | 1.80 ms | 1.50 ms |
| 10 类 × 10 | 100 | 1 | 47.1 ms | 9.50 ms | 8.00 ms | 9.10 ms |
| (25, 12, 12) 紧边界 | 49 | 1 | 10.8 ms | 2.10 ms | 1.80 ms | 1.60 ms |
| 10 类 × 10 | 100 | 2 | 41.3 ms | 7.90 ms | 7.40 ms | 8.30 ms |
| 频数 1..15（互不相同） | 120 | 1 | 127 ms | 26.7 ms | 25.8 ms | 33.3 ms |
| 频数 1..20 | 210 | 1 | 896 ms | 166 ms | 186 ms | 333 ms |
| 频数 1..25 | 325 | 1 | 4.74 s | 0.83 s | 1.13 s | 2.45 s |

<p align="center">
  <img src="assets/benchmark.svg" alt="基准图：Python 与 Go、C++、C 的单次洗牌耗时" width="100%">
</p>

对照（同样实例）：

- **拒绝采样**（随机洗牌、不合法就重来）：5 歌手 × 6 首平均要洗 **238** 次；10 × 10 要 **12,486** 次；紧实例 (25, 12, 12) 要 **6.3×10¹³** 次。
- **贪心洗牌**：8–56% 的运行卡死；成功时的分布相对均匀分布的 TV 偏差最高 0.36。
- 最接近的精确先例（2023 年 Stack Overflow 上的「剩余频数直方图」记忆化 DP）：10 × 10 要 26.5 s、923,771 个状态；频数 1..12（N=78）在 75 s 内跑不完。ECS 处理频数 1..25（N=325）只要 0.83 s（Go）。

## 算法原理

<p align="center">
  <img src="assets/pipeline.svg" alt="ECS 流程：内容与上限、补全数 oracle、候选权重、采样与更新" width="100%">
</p>

设第 `i` 类有 `n_i` 个元素，`N = Σ n_i`，连续段上限 `r_i`（默认 `r_i = 1`，即同类不相邻）。合法类别词的总数为

```
A(n) = ( Σ_J J! · [x^J] ∏_i T^(n_i, r_i)(x) ) / ∏_i n_i!
T^(s,r)[j] = S^(s,r)[j] · s!/j!,    S^(s,r)[j] = Σ_{t=j..s} comp_r(s,t) (−1)^(t−j) C(t−1, j−1)
```

其中 `comp_r(s,t)` 是把 `s` 写成 `t` 个长度不超过 `r` 的正整数之和的方案数。这是经典的 Smirnov 词 / Simon Newcomb 计数的「段膨胀」推广（每个类别的段长上限为 `r_i`）。所有系数都是**整数**（多项式 `T` 首一），全程使用精确大整数，**没有任何浮点**。

**逐类采样。** 每一步对每个候选类别 `c` 计算「以 `c` 开头的合法补全数」：固定其它类别的计数，令 `W_c(s)` 为 `c` 出现 `s` 次时的合法词数，定义

```
R_c(0) = W_c(0),   R_c(s) = W_c(s) − Σ_{j=1..min(r_c,s)} R_c(s−j)
```

则 `R_c(s)` 是首字母**不是** `c` 的合法词数，放下 `c` 的权重为 `Σ_j R_c(m_c − j)`；若带续接状态 `(上一个类别 p, 当前连续长度 ℓ)`，则 `p` 至多还能连续放 `r_p − ℓ` 个。按权重比例抽下一个类别，条件概率恰好等于「以 c 开头的补全数 / 当前状态的补全总数」；连乘 `N` 步后每个合法词的概率恰为 `1 / A(n)`。

**增量维护。** 保留乘积 `Q = ∏ T_i`；`Q / T_c` 是首一多项式的精确长除；`V_c[b] = Σ_a H[a]·(a+b)!` 把剩余乘积与阶乘收缩；`(剩余计数, 上限)` 相同的候选类别共享同一条链（每个签名只算一次）。整次洗牌为 `O(N³)` 次大整数运算。

完整推导、证明、算例与复杂度分析见 **[docs/algorithm.md](docs/algorithm.md)**；新颖性核对与先前工作见 **[docs/novelty.md](docs/novelty.md)**。

## 验证

所有实现共用同一套测试，并且彼此逐项一致：

- **4,464** 组 `(counts, caps)` 穷举（k ≤ 4、N ≤ 7、caps ∈ {1,2}）的计数与暴力枚举完全相等。
- **482 个状态 / 1,519 个 (状态, 候选) 对**：`Weights` 的每一项都与暴力补全数精确相等（含混合 caps 与续接状态）。
- **χ² 均匀性检验**（`(2,2,1)`、`(2,2,2)`、`(2,2,1,1)`、混合 caps 的 `(3,2,1)`、cap 2 的 `(3,3)`、紧边界 `(7,3,3)`、全不同频数 `(1,2,3)`）与续接检验全部通过。
- **边界实例** `(25,12,12)`：`A(n) = C(24,12) = 2,704,156`；100 次采样全部呈强制交替结构。
- **`unrank`** 对 4 个小实例枚举 `0..A−1`，得到的词集合与暴力枚举一致且为字典序。
- **差分测试**：Go、C++、C 的命令行与 Python 参考在 80 个随机实例上计数一致、54 个可行实例的首步权重向量逐项一致；Go、C++、C 之间在 25 个中等实例上计数与权重逐项一致。
- **C / C++ 大整数自测**：Knuth Algorithm D 除法与逐位参考实现对拍 20,000 组随机样例；C 测试在 ASan、UBSan、LeakSanitizer 下无报错。

```sh
make test      # 全部测试 + 跨语言对拍
```

## API 一览

| | Python（`python/ecs.py`） | Go（`go/`） | C++（`cpp/ecs.hpp`） | C（`c/ecs.h`） |
|---|---|---|---|---|
| 合法词计数 | `count_valid(counts, caps)` | `CountValid(counts, caps)` | `ecs::countValid` | `ecs_count_valid` |
| 可行性 | `count_valid(...) > 0` | `Feasible` | `ecs::feasible` | `ecs_count_valid > 0` |
| 采样器 | `ExactConstrainedShuffle` | `NewSampler` | `ecs::Sampler` | `ecs_sampler_new` |
| 精确权重 | `sampler.weights()` | `Sampler.Weights()` | `Sampler::weights` | `ecs_sampler_weights` |
| 洗牌 | `exact_shuffle(counts, caps, previous, previous_run)` | `ExactShuffle(counts, Options{...}, rng)` | `ecs::exactShuffle` | `ecs_sampler_shuffle` |
| 确定性 unrank | `unrank(counts, caps, rank)` | `Unrank` | `ecs::unrank` | `ecs_unrank` |
| 填入具体元素 | `assign_tracks(word, tracks)` | `AssignTracks[T]` | `assignTracks<T>` | `ecs_assign_tracks` |

所有采样器都接受同样的选项：`caps`（每个类别的最大连续长度，默认全 1）、`previous`（前缀末尾已有的类别，可以不在 `counts` 里）、`previous_run`（已连续出现次数）、`previous_cap`（`previous` 不在 `counts` 里时的上限）。

## 常见问题

**怎么让歌单里同一歌手不连播？**
统计每个歌手的曲目数，调用 `exact_shuffle([n_1, …, n_k])`，再用 `assign_tracks(word, tracks_by_artist)` 填入具体曲目。每个歌手内部的曲目再做一次随机排列，因此**所有合法曲目排列等概率**。想让当前正在播放的曲目不冲突地接着洗，传 `previous=<当前歌手>, previous_run=1`。

**`random.shuffle` 洗完不合法就重来，不够用吗？**
不够。随机排列本身合法的概率下降很快：5 歌手 × 6 首是 0.42%（平均约 238 次重试），10 × 10 是 0.008%（约 12,486 次），紧实例 `(25,12,12)` 是 1.6×10⁻¹⁴（约 6.3×10¹³ 次）。对于可行但紧的计数，它实际上永远跑不完。

**贪心洗牌（「从允许的类别里按剩余数量加权随机选」）呢？**
会卡死：在中小实例上死路率 19–56%（取决于变体）；而且卡死后重来直到成功，分布仍然有偏（N=8 时 TV 偏差最高 0.36，加权变体也有 0.12–0.28）。ECS 不会卡死，而且精确均匀。

**怎么随机化试次顺序，要求同一条件不连续出现超过两次？**
传 `caps=[2, 2, …]`（或按类别分别指定）。计数 oracle 和采样器原生支持带连续段上限的词（`(3,2,1)` + caps `(2,2,1)` 已通过 χ² 检验）。

**输出真的均匀吗？**
在所有合法类别序列上精确均匀。每一步抽到类别 c 的概率 = 「以 c 开头的合法补全数」/「当前状态的合法补全总数」，全部用精确整数计算；这些条件概率的连乘对每个合法词恰好等于 `1/A(n)`——没有浮点舍入，也没有拒绝。测试既逐状态核对权重，也做端到端 χ² 检验。

**能复现某一次洗牌结果吗？**
可以。`unrank(counts, caps, rank)` 把任意整数 `0 ≤ rank < A(n)` 确定性地映射为字典序第 rank 个合法词。随机抽一个均匀的 `rank` 再 unrank，就是可复现、可审计的随机化；原生命令行也支持 `--seed`。

**能接着现有播放队列继续洗吗？**
可以。`previous`（配合 `previous_run`、`previous_cap`）表示「前缀末尾已经是 `previous` 连续出现 `previous_run` 次」。若 `previous` 不在 `counts` 里（例如该歌手已没有剩余曲目），用 `previous_cap` 指定它的连续段上限。

**复杂度是多少？该用哪个语言版本？**
一次完整洗牌是 `O(N³)` 次大整数运算（每项 `O(N²)`）。几百项以内，原生版本在毫秒到一秒内完成；Python 参考实现慢 5–20 倍，主要用作可读参考和测试 oracle。实测大实例上 Go 最快，C++ 接近，C 版本是可移植 ISO C11、通常是 Go 的 2–3 倍耗时。

**为什么没有加权（非均匀）版本或「至少间隔 d 个」的约束？**
不在 v0.1 范围内（见路线图）。连续段上限约束的是相邻重复（`r_i` 任意）；一般间隔 `d`、加权采样、部分洗牌是自然的后续工作。

**能只从 N 个里抽 L < N 个吗？**
暂不支持（路线图）。当前 API 是固定内容的：每个元素恰好放一次。

## 路线图与边界

- [x] 精确均匀采样、按类别 caps、续接状态、确定性 unrank、具体元素分配
- [x] Python、Go、C++20、C11 四种实现，全部交叉验证
- [x] 按 `(剩余计数, 上限)` 签名去重，共享权重链
- [ ] 部分序列均匀采样（不放回抽 `L < N` 个，带不相邻约束）
- [ ] 加权分布（Boltzmann / 按元素权重）
- [ ] 超越相邻的约束（如相同类别至少间隔 `d > 1`）
- [ ] 更多语言绑定（Rust、WASM、Swift、Kotlin）与 PyPI / crates.io / pkg.go.dev 发布

已知边界：整数模型统计的是类别序列，同类别内的具体元素在 `assign_tracks` 之前是可互换的；可行性直接由 `A(n) > 0` 判定；包级缓存不是线程安全的；C/C++/Go 命令行参数兼容，但同一个 `--seed` 在不同语言里产生不同序列（各自使用自己的 PRNG）。

## 文档

- [docs/algorithm.md](docs/algorithm.md) — 形式化模型、块多项式推导、R 链采样器、正确性证明、复杂度、算例
- [docs/benchmarks.md](docs/benchmarks.md) — 方法学、完整冷/热缓存表、基线、与先例实现对比
- [docs/novelty.md](docs/novelty.md) — 哪些是经典结论、最接近的先例、ECS 新增了什么、参考文献
- [docs/launch-kit.md](docs/launch-kit.md) — 仓库描述、Topics、SEO 关键词表、发布文案草稿

## 引用

```bibtex
@software{exact_constrained_shuffle,
  title  = {Exact Constrained Shuffle (ECS): exact uniform sampling of run-capped multiset permutations},
  author = {Schallophy},
  year   = {2026},
  url    = {https://github.com/Schallophy/exact-constrained-shuffle},
  note   = {Version 0.1.0, MIT License}
}
```

## 参与贡献

欢迎提 Issue 和 PR，见 [CONTRIBUTING.md](CONTRIBUTING.md)。底线很简单：权重必须是精确整数，任何新代码路径的权重必须逐位一致，每种实现都要通过同一套测试与跨语言对拍。

如果它帮你摆脱了重试循环或有偏的洗牌，**点个 ⭐ 能让更多人找到它。**

## 许可证

[MIT](LICENSE) © 2026 Schallophy