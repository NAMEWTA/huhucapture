# huhucapture 语言资源

[项目首页](../README.md) · [English guide](readme.en-us.md)

Windows 和 Linux 只支持[简体中文](../lang/简体中文.zh-CN.json)（`zh-CN`）和[英语](../lang/English.en-US.json)（`en-US`）。在设置中切换语言即可立即生效。

两份 JSON 使用带 BOM 的 UTF-16，由 Qt 资源系统嵌入应用。Windows 安装包还在 `lang/` 下附带这两份文件。应用不扫描安装目录或用户目录中的语言包，修改翻译后需要重新构建。

## 翻译约定

产品名称统一写为 `huhucapture`，保留命令、路径、快捷键和参数的原始拼写。工具条按 44 逻辑像素点击区、24 逻辑像素图标布局，按钮译名应简短，避免挤压窄面板。

`tool.number` 表示普通序号图形，`tool.annotation` 表示拖出矩形并填写说明的范围批注，二者要能明确区分。新增语言键时同步两份语言；添加提示前核对实际交互，尤其不要把拖动矩形描述为单击放置。

| `annotation` 键 | 含义 |
| --- | --- |
| `title` | 右侧说明栏标题 |
| `placeholder` | 多行输入提示 |
| `empty` | 空备注的导出占位 |
| `addHint` | 拖出矩形范围的引导 |
| `edit` | 当前编号的编辑标题 |
| `remove` | 删除当前批注 |
| `collapse` | 收起说明栏 |
| `saveHint` | 图片和说明一起导出的提示 |
| `exportFailed` | 完整结果无法导出的提示 |

用户写入的说明不属于翻译资源，支持换行并参与完整导出排版。界面可显示摘要，但导出不能借助译文截断用户内容。交互与布局见 [批注说明](annotations.md)。语言文件只存字符串，不加入脚本、链接推广或外部服务依赖。

## 共享服务与回退

`src/services/localization/LanguageCatalog` 是 Qt 窗口共用的语言服务。qrc 直接嵌入原文件字节，不另抄一套翻译到 C++。缺键、空字符串或错误类型逐键回退到内置英语；英语仍无该键时显示键名。

旧设置指定了不支持的语言或所选资源不可用时，本次显示回退到英语并返回详细错误。`requestedCode` 保留用户选择，`effectiveCode` 反映实际显示语言；服务不会擅自改写设置，窗口应向用户说明回退原因。如果嵌入英语本身无法读取，则载入失败并保留此前可用目录，不能把空对象当作成功。

一个应用只装配一个 `LanguageCatalog`，窗口通过 `text(QStringView)` 和 `changed()` 使用同一状态。载入新语言后清空解析缓存，窗口重新布局并关闭或重新定位弹层。调用在应用所属线程进行；导出和后台任务接收文本副本，不跨线程读取可变缓存。语言服务不拥有设置窗口，也不承担配置保存。

## Qt 标准对话框

项目的两份 JSON 不包含 Qt 自己的文件对话框和标准按钮。宿主另持有一个很薄的
`QtTranslations`，按同一 `LanguageCatalog::effectiveCode()` 调用官方
`QTranslator::load(QLocale, "qtbase", "_", directory)`。目录来自部署的
`qt.conf` 所解析的 `QLibraryInfo::TranslationsPath`；安装树携带与锁定 Qt
SDK 一致的原始编译 `.qm`，不把标准对话框字符串再抄进 C++。

切换语言会移除原翻译器并安装新目录，现有 Qt 标准按钮收到真实
`LanguageChange` 后重译；选择英文则恢复 Qt 的原文，不要求冗余英文 QM。
复用依据为固定 Qt 的
[QTranslator](https://github.com/qt/qtbase/blob/5af1a37e31a869cd6eb8a73d82e2c71a450e6634/src/corelib/kernel/qtranslator.cpp)
和 [QDialogButtonBox](https://github.com/qt/qtbase/blob/5af1a37e31a869cd6eb8a73d82e2c71a450e6634/src/widgets/widgets/qdialogbuttonbox.cpp)
实现，属于使用其公开接口，并未复制 Qt 翻译代码。

部署时只安装 `qtbase_zh_CN.qm`。文件缺失时，设置中的语言行会说明部分对话框使用默认语言。操作系统管理的原生文件选择器仍由系统语言与桌面后端决定。

## 验证边界

`qt_language_catalog` 核对可选语言、内嵌翻译、缓存刷新和不支持的语言代码回退。`qt_standard_translations` 检查 Qt 标准按钮的中英文切换与缺少翻译文件时的行为。

## English

Choose Simplified Chinese or English in Settings. Both UTF-16 JSON files in `lang/` are embedded at build time. External language packs are ignored. Unsupported language codes fall back to English without rewriting saved preferences.
