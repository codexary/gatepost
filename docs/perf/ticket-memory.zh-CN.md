[English](ticket-memory.md) | 简体中文

# reload 期间的票务存储内存

合成的 30,000 张票 churn 实验依次加载 30,000、10,000 和 20,000 张票。`tools/memory_churn.c` 每次 reload 后从 `/proc/self/status` 读取 `VmRSS`，并读取 glibc 的 `mallinfo2`。`arena_kb` 是 glibc 堆 arena 的大小，不是新的票务 arena。分配器可能保留已释放的页，因此 `free_kb` 不等于泄漏。

最初逐条分配的版本（`feat(gated): allocate barcode records during ticket reload`）为每个条码单独分配内存，`gate_store_free` 却只释放数组。LeakSanitizer 在 `test_tickets` 中报告 `gate_store_load` 的 **13 次分配共 76 bytes** 泄漏。Memcheck 独立报告 **13 个 definitely lost 块共 76 bytes**。加入释放循环后，Memcheck 报告 **0 bytes、0 blocks**，ASan 测试套件通过。检出 `test(gated): reproduce reload leak with LSan and Memcheck` 这次提交，运行 `sh scripts/ticket-leaks.sh`，即可看到这两份报告。

在同一次实验中，逐条分配（泄漏已修）与每份列表一块条码 arena 的版本分别运行 `memory_churn 21 30000`，各重载 21 轮。两版使用同一工具、同一容器镜像，环境为 Apple 芯片宿主上的 Docker Desktop（Linux `7.0.14-linuxkit`，aarch64，glibc 2.36）。第 0–3 轮的票数依次为 30,000、10,000、20,000、30,000，结果如下，单位均为 kB：

| 分配方式 | RSS（第 0、1、2、3 轮） | glibc 空闲空间（第 0、1、2、3 轮） |
| --- | --- | --- |
| 逐条分配，泄漏已修 | 2696、2696、2852、3640 | 15、1050、756、1234 |
| 每份列表一块条码 arena | 2216、1592、1892、2832 | 126、125、128、756 |

两组是同一环境下分别运行两个版本的结果，比较的是相同轮次与票数；RSS 仍会随机器和分配器状态而变化。这些数是在每轮重载后采样的，不代表重载峰值。新列表完整构建后才替换旧列表，因此重载期间新旧两份列表会同时占用内存。

对于 512 MiB 设备，操作系统、扫码器、日志和其他服务必须有明确预留。规划预算为这些组件 256 MiB、page cache 和临时工作 128 MiB、`gated` **最多 128 MiB**。这只是规划额度，并非已测得的峰值保证。30,000 张票的结果远低于额度；后续分页实验会测试 500,000 张票的文件和实际工作集。部署时，如果新旧两份完整列表之和会超过 128 MiB 的闸机 cgroup 限制，应拒绝列表或 reload。

加载器只读取一次有界文件快照，分配前检查 128 MiB 预算。重新加载时，旧票单也计入预算。旧票单的 arena 按实际分配的 `file_size + 1` 字节计入 `arena_bytes`，而不是累加各条码的字符串长度。后者会漏算 CR LF 字节和文件尾部字节。4 KiB 预算测试先加载 30 条 CR LF 记录（arena 为 1,951 字节），再拒绝 21 条记录的重新加载：两个 arena 和索引共需 4,112 字节。旧算法只会计入 4,081 字节，因而错误放行。
