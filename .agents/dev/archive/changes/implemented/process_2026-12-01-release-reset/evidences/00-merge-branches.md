# 00 全部分支合并证据

远端 `main` 已推进到 `7b0d1ca8dacab5f1aee251452652959eb6f3f5fd`。其双亲为原 `main` `6cf336b79603d8665bd018c0186b964dfb0c2498` 和最后一个诊断分支 `5680df415b12ad7fbd877b88f6f6a06f745c8d9f`。[合并提交](https://github.com/NAMEWTA/huhucapture/commit/7b0d1ca8dacab5f1aee251452652959eb6f3f5fd) · [票据](../tasks/00-merge-branches.md)

使用独立工作树运行 `git merge --no-ff --no-commit`。分支携带的系统来源、Launchpad 与归档文件名修复已进入 `main`。暂存的其余 6 个文件是单次诊断和缩小后的 CI 配置，依赖固定历史制品、旧验证入口及过渡更新桥。合并保留当前 Windows/Linux Qt 验证矩阵和全新安装发布流程。

合并前后 Git 文件树同为 `df185d1b718896dea2c23973b43e313c6853ab3a`。本地 `ctest --preset core --parallel 4` 45 项通过。重新读取 GitHub 上全部 10 个 heads，并用 `git merge-base --is-ancestor` 对除 `main` 外 9 个分支逐一核对。查询本地未合并分支为空。
