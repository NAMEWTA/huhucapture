#include "services/localization/LanguageCatalog.h"

#include <QFile>
#include <QJsonValue>
#include <QResource>

#include <array>
#include <utility>

// Q_INIT_RESOURCE must be outside a C++ namespace. The explicit reference also
// retains the qrc object when this service is linked as a static library.
static void initializeLanguageResources()
{
    static const bool initialized = [] {
        Q_INIT_RESOURCE(huhucapture_languages);
        return true;
    }();
    (void)initialized;
}

namespace HuhuCapture::Localization {
namespace {

struct Builtin {
    const char16_t* name;
    const char16_t* code;
    const char16_t* file;
};

constexpr std::array<Builtin, 2> builtins{{
    {u"简体中文", u"zh-CN", u"简体中文.zh-CN.json"},
    {u"English", u"en-US", u"English.en-US.json"},
}};

QString resourcePath(const Builtin& entry)
{
    return QStringLiteral(":/huhucapture/lang/") + QString::fromUtf16(entry.file);
}

QString builtinPath(const QString& code)
{
    for (const auto& entry : builtins)
        if (QStringView(entry.code) == code) return resourcePath(entry);
    return {};
}

Config::JsonTextResult readCatalog(const QString& path, QJsonObject& output)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {Config::TextError::EmptyDocument, file.errorString()};
    if (file.size() > Config::maximumJsonBytes)
        return {Config::TextError::Size, QStringLiteral("Language file exceeds the JSON size budget")};
    const auto data = file.read(Config::maximumJsonBytes + 1);
    if (file.error() != QFileDevice::NoError)
        return {Config::TextError::EmptyDocument, file.errorString()};
    return Config::parseJsonObject(data, output);
}

QString lookup(const QJsonObject& object, QStringView key)
{
    const auto sections = key.toString().split(u'.');
    if (sections.size() < 2) return {};
    QJsonValue value(object);
    for (const auto& section : sections) {
        if (section.isEmpty() || !value.isObject()) return {};
        value = value.toObject().value(section);
    }
    return value.isString() ? value.toString() : QString{};
}

} // namespace

LanguageCatalog::LanguageCatalog(QObject* parent)
    : QObject(parent)
{
    initializeLanguageResources();
}

QVector<LanguageEntry> LanguageCatalog::available() const
{
    QVector<LanguageEntry> entries;
    for (const auto& entry : builtins)
        entries.append({QString::fromUtf16(entry.name), QString::fromUtf16(entry.code), resourcePath(entry)});
    return entries;
}

LanguageResult LanguageCatalog::load(const QString& code)
{
    LanguageResult result;
    result.requestedCode = code;
    QJsonObject english;
    result.error = readCatalog(builtinPath(QStringLiteral("en-US")), english);
    if (!result.error.ok()) return result; // Keep a previously working catalog.
    const auto source = builtinPath(code);
    QJsonObject selected;
    if (source.isEmpty())
        result.error = {Config::TextError::EmptyDocument, QStringLiteral("Selected language file was not found")};
    else result.error = readCatalog(source, selected);
    result.fellBack = !result.error.ok();
    result.effectiveCode = result.fellBack ? QStringLiteral("en-US") : code;
    result.source = result.fellBack ? builtinPath(QStringLiteral("en-US")) : source;
    current_ = result.fellBack ? english : selected;
    english_ = std::move(english);
    requested_ = code;
    effective_ = result.effectiveCode;
    cache_.clear();
    result.usable = true;
    Q_EMIT changed();
    return result;
}

QString LanguageCatalog::text(QStringView key) const
{
    const auto ownedKey = key.toString();
    const auto cached = cache_.constFind(ownedKey);
    if (cached != cache_.cend()) return cached.value();
    auto value = lookup(current_, key);
    if (value.isEmpty()) value = lookup(english_, key);
    if (value.isEmpty()) value = ownedKey;
    cache_.insert(ownedKey, value);
    return value;
}

} // namespace HuhuCapture::Localization
