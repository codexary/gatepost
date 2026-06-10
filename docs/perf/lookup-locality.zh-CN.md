[English](lookup-locality.md) | 简体中文

# 查找的局部性

`scripts/lookup-locality.sh` 为两种查找生成同一批 500,000 张合成票。数组路径在只读映射中的 128-byte 排序记录上做 binary search。open-addressing 路径使用负载因子低于 0.5 的 8-byte hash/index slots，以及单独的 32-byte key array；原记录数组仍由文件映射。500,000 张票的索引约需 24 MiB。两个模式计时前都构建该索引，使 Cachegrind 的全进程总数包含相同的准备工作。基准使用固定 xorshift seed、50% 命中和 50% 未命中、一次 warm-up，随后进行 30 轮、每轮 50,000 次查找；百分位是**每轮平均每次查找的 ns**，不是单次调用延迟的百分位。两种模式的 checksum 相同。

在 arm64 LinuxKit 内核 `7.0.14-linuxkit` 的 build container 中，release build 测得：

| 查找方式 | p50 ns | p95 ns | p99 ns | Cachegrind D1 misses | Cachegrind LLd misses |
| --- | ---: | ---: | ---: | ---: | ---: |
| 排序记录数组 | 246.7 | 346.6 | 384.5 | 1,925,844 | 1,866,711 |
| 紧凑 hash 索引 | 146.6 | 345.1 | 356.2 | 1,813,784 | 1,807,476 |

hash 路径的中位数约降低 40.6%；在准备工作相同的全进程基准中，Cachegrind 的 D1 misses 约少 5.8%。arm64 容器中的 Cachegrind 提示无法自动识别 cache 配置，使用默认值；这些是模拟的 cache 计数，不是硬件计数器。`perf stat -e dTLB-load-misses,cache-misses` 因权限不足而失败，因此**没有测得硬件 TLB misses**。hash 索引的查找工作集较小，这是根据访问模式作出的推断，不是 TLB 的实测结果。

`gated` 现在为 `.gpb` 文件构建并使用紧凑索引。限制为 128 MiB 的容器完成了首次入场、重复票拒绝和未知票拒绝。索引构建时间与 cgroup 峰值内存尚未测量，因此 128 MiB 限制是需要在设备上验证的实验额度；单靠查找延迟不能支持更低限制。`libgate` 保留排序记录路径，以便回退和比较。
