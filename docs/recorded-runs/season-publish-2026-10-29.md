# Season list publish, 2026-10-29

- Run by: Wang Hao
- Commit: `289686e299f6d5c6bdebd1c79835b654545aadae` (`feat(lab): publish the season list as signed text`)
- Commands, from the repository root: `docker compose -f lab/compose.yaml logs dc`; in a fresh venue lab
- Output: the output of `docker compose logs dc`.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
dc-1  | level=INFO event=season state=published count=20000 bytes=3488890 sign_ms=223
```
