# HTTP sync check after an interrupted download, 2026-07-29

- Run by: Noah Williams
- Commit: `6ad12ccd837e438d4c6cf552359952cac53f215a` (`fix(hub): resume HTTP transfer at next missing byte`)
- Commands, from the repository root: the cut steps of `lab/http-sync-cut.sh` (without its own checksum comparison), then `sh lab/http-sync-verify.sh`
- Output: the output of `sh lab/http-sync-verify.sh`.

The output lines are shown as printed.
输出各行照原样列出。

```text
expected=647e32da0b2757e6ddf4b69b9d51398779cd68de2f657e3a74010bffac1aeff2
actual=647e32da0b2757e6ddf4b69b9d51398779cd68de2f657e3a74010bffac1aeff2
```
