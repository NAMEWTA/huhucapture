#include "services/localization/LanguageCatalog.h"

#include <QCoreApplication>
#include <cstdlib>
#include <iostream>

using namespace HuhuCapture::Localization;

namespace {
void require(bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    LanguageCatalog catalog;
    const auto entries = catalog.available();
    require(entries.size() == 2 && entries[0].code == QStringLiteral("zh-CN")
        && entries[1].code == QStringLiteral("en-US"), "Only Simplified Chinese and English are available");
    for (const auto& entry : entries) {
        const auto loaded = catalog.load(entry.code);
        require(loaded.usable && !loaded.fellBack && loaded.effectiveCode == entry.code,
            "Load actual shipped UTF-16 language resource");
        require(!catalog.text(u"annotation.exportFailed").isEmpty()
            && catalog.text(u"annotation.exportFailed") != QStringLiteral("annotation.exportFailed"),
            "Shipped translation lost the complete-export error");
        require(catalog.text(u"unrecognized.translation.key") == QStringLiteral("unrecognized.translation.key"),
            "Unknown keys must remain diagnosable");
    }
    for (const auto* code : {"zh-TW", "ja-JP", "ru-RU", "id-ID", "fr-FR", "zh"}) {
        require(!catalog.load(QStringLiteral("zh-CN")).fellBack
            && catalog.text(u"tool.rect") != QStringLiteral("Rectangle"), "Switch to Chinese");
        const auto requested = QString::fromLatin1(code);
        const auto result = catalog.load(requested);
        require(result.usable && result.fellBack && catalog.requestedCode() == requested
            && catalog.effectiveCode() == QStringLiteral("en-US")
            && catalog.text(u"tool.rect") == QStringLiteral("Rectangle"), "Unsupported locale restores English");
    }
}
