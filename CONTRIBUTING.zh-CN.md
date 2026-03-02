[English](CONTRIBUTING.md) | 简体中文

# 贡献指南

每个拉取请求只处理一项改动，并附上相应的测试和文档。中英文指南应同步更新。

## 分支和提交

分支名采用 `<type>/<topic>`，主题要简短，单词之间用连字符连接，例如 `fix/ticket-lookup`。

提交标题采用 `type(scope): summary`。类型使用 `feat`、`fix`、`test`、`docs`、`style`、`chore`、`perf`、`refactor` 或 `revert`。括号内写受影响的范围，例如 `gated`、`libgate` 或 `repo`。摘要使用祈使句，以动词原形说明要做的事，例如 `fix(gated): reject unknown tickets`。

## 发起拉取请求前

安装 Docker，在仓库根目录运行以下命令。先重新构建镜像，确保它与当前检出的代码一致：

```sh
./scripts/dev.sh build-image
./scripts/dev.sh shell
```

进入构建容器后，依次使用 `CMakePresets.json` 中的四组 preset 完成配置、构建和测试：

```sh
for preset in debug release asan tsan; do
    cmake --preset "$preset" &&
    cmake --build --preset "$preset" &&
    ctest --preset "$preset" --output-on-failure || exit "$?"
done
```

`debug` 和 `release` 用于检查两种构建配置；`asan` 检查内存访问错误和未定义行为，`tsan` 检查数据竞争。通过脚本进入的容器 shell 已配置诊断工具所需的权限。

继续在同一容器中，使用镜像内的 clang-format 和仓库的 `.clang-format` 检查 C 源文件及头文件，跳过 Git 元数据、构建产物和第三方代码：

```sh
find . -type d \( -name .git -o -name build -o -name third_party \) -prune -o \
    -type f \( -name '*.c' -o -name '*.h' \) \
    -exec clang-format --dry-run -Werror {} +
```

如有检查失败，修复后重新运行相关检查。全部通过后，用 `exit` 退出容器。在拉取请求中说明改动原因、具体改动，以及验证所用的命令和结果。

## 评审与合并

按照[团队指南](docs/team.zh-CN.md)中的职责和 `CODEOWNERS` 中的路径规则邀请评审。每个受影响的领域都须至少有一名负责人批准；涉及多个领域时，应分别邀请相应负责人。涉及安全、网络或运营职责时，也应邀请对应负责人参与。

合并前，所有必需的 CI 检查都必须通过。CI 只在拉取请求上运行，分支推送不会触发。发起拉取请求前必须完成本地检查。
