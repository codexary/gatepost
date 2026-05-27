[English](ticket-paging.md) | 简体中文

# 体育场票务文件的分页

`tools/gen_binary_tickets.py` 生成**合成**且排序的记录。v1 文件使用 little-endian：32-byte header（0–7 为 `GPST0001`，8–15 为 unsigned 64-bit 记录数，16–19 为 unsigned 32-bit 记录大小 128，20–31 为零），随后是 128-byte 定长记录。每条记录的 0–31 bytes 是以 NUL 结尾的 ASCII 条码，32–35 是 32-bit flags，余下 92 bytes 保留。记录本身就是排序索引。`gated` 用 `mmap` 只读打开 `.gpb` 文件；单独的 bitset 记录已入场票，因此映射数据保持不可变。reload 先映射新文件，再撤销旧映射。

`scripts/ticket-paging.sh` 生成 500,000 条记录，共 **64,000,032 bytes**，随后在 build image 内分别不限制内存和使用 `--memory=32m` 运行 `page_faults`。本次运行使用 arm64 LinuxKit 内核 **7.0.14-linuxkit**。`getrusage` 报告每个阶段的缺页增量。运行前的 `posix_fadvise(POSIX_FADV_DONTNEED)` 只是请求内核丢弃该文件的缓存页；它是 advisory hint，不是有特权的全局 cache drop。其他进程读过的文件页可能仍留在 cache。稀疏读取使用 `MADV_RANDOM`，完整扫描使用 `MADV_SEQUENTIAL`。

| 阶段 | 无限制：ms / minor / major | 32 MiB：ms / minor / major |
| --- | ---: | ---: |
| 冷启动稀疏扫描（每 256 条） | 39.096 / 2 / 1954 | 41.310 / 2 / 1954 |
| 稳态稀疏扫描 | 0.019 / 0 / 0 | 0.022 / 0 / 0 |
| 首次完整扫描 | 22.153 / 995 / 487 | 27.839 / 1004 / 488 |
| 下一次完整扫描 | 3.168 / 0 / 0 | 18.293 / 555 / 1 |
| 第五次稳态完整扫描 | 2.768 / 0 / 0 | 13.382 / 555 / 1 |

受内存限制的完整扫描反复缺页，耗时约为无限制热扫描的 4–6 倍。缺页和延迟随 host cache 状态变化；脚本记录内核和 cgroup 限制，便于如实比较。128-byte 布局把条码放在开头，以利稀疏查找，但完整扫描仍触碰全部 64 MB。因此这份列表的闸机预算采用**留有余量的 128 MiB 限制**，而非 32 MiB；`madvise` 可以提示访问模式，却无法让 64 MB 工作集装入 32 MB。

重新加载时，先映射并验证新文件，再按 barcode 继承已使用状态，最后释放旧映射。未终止或未排序的记录会被拒绝。
