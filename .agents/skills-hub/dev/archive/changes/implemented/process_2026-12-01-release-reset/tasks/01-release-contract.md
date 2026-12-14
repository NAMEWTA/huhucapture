# 01 建立全新安装的发布入口

交付 [发布规格](../spec.md#同源候选) 所列版本源、声明、发行说明和新的显式发布流程。

- 正式发布要求 canonical main、同源验证和成功正式 aggregate。Windows、Linux 必须各有成功的 production Qt About 实际包下载步骤。
- 公开旧标签已不作为正常发布输入。旧版号冲突在一次性 [切换票据](03-cutover.md) 处理，普通发布器继续拒绝已有 tag、draft 和 Release。
- Linux 原始材料收集对同一个官方请求至多重试两次 HTTP 503。持续失败保留最后原始错误并阻断。
- 检查版本生成、工作流声明、源材料校验与测试。复用旧的成功原生运行只核对新准入逻辑能找到实际步骤。

[验收报告](../evidences/01-release-contract.md)
