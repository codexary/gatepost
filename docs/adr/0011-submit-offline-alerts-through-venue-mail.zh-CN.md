[English](0011-submit-offline-alerts-through-venue-mail.md) | 简体中文

# ADR 0011：通过场馆邮件服务提交闸机离线告警

- 状态：已接受
- 日期：2026-07-22
- 决策人：Ingrid Larsen、Ben Carter、Noah Williams；Grace Kim 就场馆需求提供意见；Fatima Zahra 负责现场验证

## 背景

2026 年 7 月 18 日的活动中，一台侧门闸机的网线松了。它继续用自己的票单和 `used` 标记做离线扫码决定。因此，同一张票有可能在这台闸机和一台在线闸机各获准一次；是否真有票被放行两次，无从得知。Fatima 到散场才发现 hub 已经听不到它。7 月 20 日，Grace 请团队在闸机沉默时给场馆经理发邮件：工作人员不能一直盯着 hub 日志，经理本来就会查看场馆邮件。

邮件服务可能已收下消息，最后的 SMTP 回复却在路上丢失。hub 必须在结果不确定时避免漏报，也不能仅因自己重启就另发一封。

## 决策

每台闸机在每秒一次的链路检查中发送 `STATS <gate-id>`。id 用来找到监视条目，不构成设备认证。已知闸机超过 `alert_after_seconds` 未报告时，hub 通过 libcurl 和场馆邮件服务的 STARTTLS 为这次离线事件提交告警；无法建立 TLS 就拒绝提交，并按配置的 CA 核对服务证书。`hub.conf` 提供 `smtp_url`、`smtp_ca`、`smtp_from`、`smtp_to`、`state_file` 和 `alert_after_seconds`；可选的 `smtp_user`、`smtp_password_file` 支持需要登录的服务，密码留在独立文件中。

hub 为每个监视条目保存 `id seen incident sent`。先把事件写入持久状态，再提交邮件；只有提交成功才把 `sent` 写入状态。同一事件的 `Message-ID` 由闸机 ID 和事件起点组成，重试时保持不变。新 `STATS` 清除事件与发送标记，下次沉默成为新事件。

## 备选方案

- 由闸机自己告警：断网的闸机发不出告警。
- 在看板显示沉默闸机：仍需有人一直看。
- 经场馆邮件服务提交：经理已经在读这个渠道；采用。

## 后果

对持续沉默、hub 与邮件服务仍可工作的事件，hub 按至少一次提交的策略重试，并用稳定的 `Message-ID` 供接收系统识别、丢弃重复副本。新报告也会清除尚未提交成功的告警，此后不再为该事件重试。它不能保证恰好一次：SMTP 接受消息和 hub 第二次保存状态是两次独立操作。闸机恢复报告时，经理不会收到恢复邮件；下次沉默是新事件。hub 自己停止时无法告警。此前从未报告、因而没有监视条目的闸机也不会被判缺席。每次 `STATS` 都重写并 `fsync` 状态文件；这里没有测量性能影响。

## 验证（2026-07-24 补充）

hub 只在状态变化时各写一次结构化的 `event=mail_alert`、`event=mail_state` 日志。`test_mail_alert` 的本地 SMTP 服务要求 STARTTLS，收下第一封却丢掉最后回复；测试检查重试沿用同一 `Message-ID`，保存 `sent` 后重启 hub 也没有第三次提交。实验停止 gate1 后 Mailpit 有一封邮件，保持 gate1 停止并重启 hub 后仍是一封。这验证了已确认提交后的重启行为，不验证接收方去重或经理实际读信。
