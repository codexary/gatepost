[English](0018-sign-tickets-and-authenticate-gates.md) | 简体中文

# ADR 0018：为门票签名并认证闸机身份

- 状态：已接受
- 日期：2026-10-16
- 决策者：Ingrid Larsen、Mateo Rossi、Ben Carter
- 被咨询人：Aisha Rahman（安全审查）、Wang Hao（出票与公钥发布）、Grace Kim（换密钥后，本季已售门票仍须有效）

## 背景

大型活动前，公司安全团队的 Aisha Rahman 审查离线入场流程，问起闸机凭什么信任 hub 发来的票单。10 月 12 日周一，Noah Williams 在 `test(lab): check that gates admit only tickets the data centre issued` 中加入 `lab/ticket-trust.sh`。向票单塞入数据中心从未签发的条码后，gate1 在 hub 可达和断开两种情况下都放行了。演练分别使用两个未签发的条码，避免在线扫描留下的已用状态干扰离线检查。

10 月 13 日周二，Wang Hao 通过 `feat(tools): define signed ticket barcodes and add a signing tool for tests and the lab` 定义签名格式，并提供代替数据中心出票的测试工具。10 月 14 日周三，`feat(gated): verify signed barcodes and their event before admission` 加入闸机检查，`feat(lab): run the venue gates on signed tickets` 让实验中的闸机开始使用签名票。Grace Kim 要求季中换密钥不能让已经卖出的票失效。

周三的 `feat(gated): authenticate scans and offline reports with a per-gate key` 和 `feat(gate-hub): check gate MACs on scans and reports` 加入请求认证。随后的审查发现，扫描的 MAC 可以用来认证报告，报告 MAC 也只覆盖 id 的前半段。10 月 15 日周四，`test(gate-hub): show that scan and report MACs are interchangeable and cover half the report id` 记录了失败用例，随后由 `fix(security): bind gate MACs to the message type and the full report id` 修复。文本行协议仍能绕过 MAC 放行；同一天的 `test(gate-hub): show that the line protocol skips gate MACs` 和 `fix(security): refuse line-protocol scans once gate keys are configured` 补上了这条路径。

周四，Noah 还在 `test(gated): show that offline uploads stop after the journal shrinks` 中复现：闸机运行期间，离线日志被截短或替换后，上传会悄悄停住。`fix(gated): start offline uploads again when the journal shrinks or is replaced` 加入自动恢复。10 月 16 日周五，`feat(gated): log the reason a ticket is rejected` 和 `feat(gate-hub): log the reason a scan or report is refused` 加入拒绝诊断。Noah 的 `test(lab): check ticket-trust results by the gate's rejection reason` 进一步核对每项注入条码的拒绝原因，以及 hub 没有收到扫描的证据，在线和离线都检查；仅有 `REJECT` 无法判断决定出自哪一端。

10 月 16 日周五中午前后，Noah 演练了从上一版升级；旧版还没有闸机 MAC，hub 拒收旧日志的第一份报告后，上传就停住了，闸机侧却没有任何提示。当天下午，`test(gated): expect a log line when the hub refuses an offline report` 记录了缺少诊断的问题，`fix(gated): log when the hub refuses an offline report` 随后补上诊断，但不会跳过被拒的行，也不会为它补签 MAC。

## 决定

1. 使用签名条码 `GP1|<key-id>|<event-id>|<ticket-id>|<seat>|<signature>`。Ed25519 签名前五个字段及其间分隔符的原始 ASCII 字节，不包括签名前的最后一个分隔符。密钥标识、活动标识、票号和座位各长 1–63 个字符，只能使用 `[A-Za-z0-9-]`；签名用 128 个小写十六进制字符表示。完整条码最长 388 字节，`GATE_BARCODE_MAX` 为 511，缓冲区另留一个字节存 NUL。数据中心负责签发，私钥始终留在数据中心；测试和实验由 `tools/ticket_sign` 代替出票系统。闸机按不同的密钥标识保存一把或两把公钥。换密钥时，先经认证渠道配置好新旧公钥，再用新标识出票；只要旧票仍需放行，就保留旧公钥，满足 Grace 对已售门票的要求。每次扫码依次检查格式、签名、活动、完整条码是否在票单中，通过后才请求 hub 决定。签名有效但不在票单里的票也不能放行。配了公钥的闸机拒绝旧格式门票；若使用映射 `.gpb` 票单，则拒绝启动，记录 `reason=signed_tickets_need_text_list`。
2. 每台闸机使用独立的 HMAC-SHA256 密钥。hub 保存全部闸机的密钥，每台闸机只保存自己的。在线扫描的 MAC 覆盖 `GS1|<gate>|<sequence>|<barcode>`，序号使用十进制表示；离线报告的 MAC 覆盖 `GR1|<gate>|<32-character id>|<barcode>`，其中 id 是完整的 32 位小写十六进制串。两种 MAC 都不包括末尾 NUL。hub 配置密钥后，扫描和报告都必须通过 MAC 校验；文本行协议的 `SCAN` 也不能例外。
3. 保留 hub 按报告 id 持久化去重的办法。MAC 覆盖完整 id，截获的报告既不能重放成第二次入场，也不能修改成一份新报告。相同 id、闸机和条码已经收录时返回成功，不再计数；id 相同而内容不同则拒绝。
4. 每次上传离线报告前，将已打开日志文件的设备号、inode 和大小与内存中的上传位置核对。文件被替换，或大小小于当前偏移量时，记录 `event=offline_upload state=offset_reset`，原因分别为 `journal_replaced`、`journal_shorter`，再从零开始上传。闸机重启后也从零开始。hub 按 id 去重，因此重新上传不会重复计数。上传被拒时，闸机记录 `hub_refused`，具体原因见同一时刻 hub 的报告日志。
5. 闸机每次拒绝扫描、hub 每次拒绝处理请求，都写一行带 `reason` 的诊断。闸机的原因有 `malformed`、`signature_invalid`（包括未知密钥标识）、`event_mismatch`、`not_in_list`、`already_used`（本地判定已用）和 `hub_rejected`（hub 返回拒绝）。这些 INFO `event=scan` 日志在继电器／LED 执行决定后写入，放行不新增闸机扫描诊断。hub 的原因有 `mac_missing`（缺扫描封装或报告 MAC）、`unknown_gate`（闸机密钥缺失、不可读或格式错误）、`mac_invalid`（MAC 编码错误或不匹配）、`invalid_barcode`（二进制扫描的条码为空、过长或含 NUL）、`invalid_report`（报告字段无效）、`report_conflict`（同一 id 已存了不同内容）、`storage_failed`，以及 `mac_required`（配了密钥后仍使用文本行协议的 `SCAN`）。hub 的请求拒绝记 `result=ERROR`，一般为 WARN，保存失败为 ERROR。hub 正常的入场决定仍保留 INFO、结果和耗时，不附加 `reason`；重复报告仍成功且不新增诊断。任何日志提及门票，都应遵循同一规则：规范签名条码只记 `ticket=<票号>`，旧格式 `GP-` 加 12 位数字记条码本身，其余只记 `length=<字节数>`。用于日志的格式解析不代表票号已获认证。诊断和决定日志不得记录完整签名条码、签名、MAC 或密钥。闸机诊断、签名模式的决定日志及 hub 扫描／报告诊断已采用此规则；未签名模式的现存例外列在下文。启动拒绝还会记录 `missing_event_id`、`invalid_event_id`、`invalid_public_keys` 或 `invalid_mac_key`；离线日志读取和解析失败分别记录 `journal_unreadable`、`invalid_line`。
6. 由 `lab/keys.sh` 在 Git 忽略的 `lab/keys/generated/` 下生成测试签名密钥、公钥文件、签名票单和每台闸机的 MAC 密钥，生成的密钥不入库。实验中，hub 挂载全部闸机 MAC 密钥，每台闸机只挂载对应的一把；签名私钥既不给闸机，也不给 hub。

## 考虑过的方案

- 由闸机为旧日志行补签 MAC：没有采用。引入 MAC，就是为了让 hub 不再信任未经密钥持有者签过的报告行。如果闸机在上传时为任意三字段行计算 MAC，能写日志却读不到密钥的人，就能借闸机伪造报告，把“能写日志”变成“能伪造报告”。
- 用每台闸机的递增序号防重放：没有采用。两端都得保存一份每台闸机的计数器，而且重启后不能丢。闸机日志丢失或恢复到旧版本后，闸机的计数器会退回去，hub 却还记着较大的值；后续报告都会被当作重放拒绝，不人工修复就会一直停传。现有的 id 去重加上覆盖完整 id 的 MAC，已经能挡住截获报告的重放和改写。在线扫描被重放时，会遇到已有的“票已使用”判断。
- hub 再验一次签名和活动：本次不做。闸机已经在请求 hub 前完成这两项检查，MAC 把请求绑定到执行检查的闸机。hub 对闸机的依赖仍列为限制。
- 让映射票单支持签名条码：本次不做。映射键固定为 32 字节，实验中的闸机和赛季入场票单都没有使用这种映射格式，本次不改它。

## 后果与已知限制

闸机断开后，仍照原来的办法，按自己的票单和本地已用状态放行。签名和活动检查把这个范围收紧为数据中心为本场活动签发的票。签名不能阻止有效票被复制；两台断开的闸机仍可能各放行一次同一张票，等报告上传后由 hub 发现重复。

以下限制仍然存在：

1. hub 不复核门票签名或活动，依赖闸机的检查和 MAC。
2. hub 的回复没有认证。
3. `LOOKUP`、`STATS`、`CONFIG` 没有认证。`STATS <gate-id>` 会把该闸机标记为刚刚出现过，因此能连接 hub 端口的人都可以让离线闸机看起来仍在线，压住它的离线告警。
4. MAC 密钥没有密钥标识，轮换时必须同时替换 hub 和对应闸机上的密钥。
5. 在线扫描没有独立的防重放机制。重放扫描会遇到“票已使用”；MAC 中的序号并不是持久化的防重放计数器。
6. 映射 `.gpb` 票单不能用于签名票。
7. 没配公钥时，闸机可选的决定日志仍原样写入 `barcode=...`，即使输入是被拒绝的签名格式也一样。为了兼容，这个格式保持不变，所以上面的日志规则还没有覆盖这条路径。诊断和决定日志也不同于离线日志：后者必须保存完整条码和 MAC，才能上传报告。
8. 升级前留在日志中的报告，只能在闸机停止对公众开放期间恢复上传。

## 升级

1. 升级前，让每台闸机在旧版上上传全部离线日志。逐台核对 hub 已保存的报告数与该闸机的日志行数相等，然后再升级。
2. 如果升级后才发现旧报告尚未上传，旧日志行只有 `<id> <gate> <barcode>`，没有 MAC 字段。闸机上传第一条这样的行时不带 MAC，hub 因而拒收。周五修复后，闸机对每个偏移量只记录一条 `level=ERROR event=offline_upload state=failed reason=hub_refused offset=…`；hub 则在每次重试时记录 `level=WARN event=report … reason=mac_missing`，只要重试继续，就大约每秒记一条。偏移量不前进，后续报告都到不了 hub，包括升级后写入、带有 MAC 的报告。这种上传阻塞不影响在线扫码。恢复时须停止闸机对公众开放：保留闸机上的密钥，让 hub 暂时不配置闸机密钥，等旧报告全部收录后，再给 hub 配回密钥。hub 没有密钥期间，携带 MAC 的在线扫描会被拒绝；演练中一张有效票也得到了 `REJECT`。四字段日志行会先被以 `invalid_report` 拒收，待密钥配回后才被收录。这段时间要尽量短：hub 没有闸机密钥时，任何能连上它闸机端口的人都能不带 MAC 提交报告和扫描，信任退回到升级前的水平。
3. 不要把旧行移出日志。这样虽然能让后续上传继续，闸机也会记录 `offset_reset`，但 hub 将永远不知道这些离线入场记录。

仍在用文本行协议的闸机，必须在配置密钥前改用携带 MAC 的二进制协议。切换到签名模式时，一并安装签名文本票单、公钥和活动标识。启动实验前先运行 `lab/keys.sh`。

## 后续：设备 TLS

下一步计划在闸机与 hub 之间加入双向 TLS。hub 的闸机端口将只接受 TLS，并要求客户端证书的 URI 标明闸机身份；第一条消息必须是 `HELLO`，声明的闸机须与证书一致。TLS 上只运行二进制协议，文本行协议无法进入这个端口。除明文测试模式外，hub 没有自己的证书就拒绝启动。

这会认证 hub 的回复，阻止未认证的对端调用 `LOOKUP`、`STATS`、`CONFIG`，防止网络上截获的在线扫描被重放，并关闭闸机端口上的文本行协议路径。它不会让 hub 开始复核门票签名或活动，不解决 MAC 密钥轮换和映射票单，也挡不住持有某台闸机被盗证书凭据及密钥的人冒充该闸机。这些是下一步的传输保护和设备身份检查，本 ADR 的改动尚未实现它们。

这项后续决定记于 [ADR 0019](0019-authenticate-devices-with-mutual-tls.zh-CN.md)。
