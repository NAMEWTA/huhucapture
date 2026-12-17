#import <Carbon/Carbon.h>

#include "platform/GlobalShortcutBackend.h"

#include <QGuiApplication>
#include <QPointer>
#include <QTimer>
#include <array>
#include <optional>
#include <utility>

namespace HuhuCapture::Platform {
namespace {
using namespace Desktop;

constexpr OSType signature = 0x68756875; // huhu
struct Chord {
    UInt32 key{}, modifiers{};
    bool operator==(const Chord&) const = default;
};

// Resolve printable keys against the active keyboard layout. Carbon registers
// virtual hardware codes, which are not the characters on non-US keyboards.
std::optional<UInt32> printableKey(QChar expected, UInt32& modifiers)
{
    const auto source = TISCopyCurrentKeyboardLayoutInputSource();
    if (!source) return {};
    const auto layoutData = static_cast<CFDataRef>(TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData));
    std::optional<UInt32> result;
    if (layoutData) {
        const auto* layout = reinterpret_cast<const UCKeyboardLayout*>(CFDataGetBytePtr(layoutData));
        const auto keyboard = LMGetKbdType();
        for (UInt32 shift : {0u, static_cast<UInt32>(shiftKey)}) {
            // Main character block plus the extra ISO key. Never map an
            // unsupported letter to an unrelated numeric keypad key.
            for (UInt16 key = 0; key <= kVK_ANSI_Grave; ++key) {
                UInt32 deadKey{};
                UniChar chars[4]{};
                UniCharCount count{};
                if (UCKeyTranslate(layout, key, kUCKeyActionDown, shift >> 8, keyboard,
                        kUCKeyTranslateNoDeadKeysMask, &deadKey, std::size(chars), &count, chars) == noErr &&
                    count == 1 && QChar(chars[0]).toUpper() == expected) {
                    result = key;
                    modifiers |= shift;
                    break;
                }
            }
            if (result) break;
        }
    }
    CFRelease(source);
    return result;
}

std::optional<Chord> nativeChord(const QStringList& keys)
{
    if (keys.isEmpty()) return {};
    // Qt's ControlModifier is Command on Cocoa. Preserve the existing config
    // spelling while displaying and registering the actual native modifiers.
    UInt32 modifiers{};
    if (keys.contains(QStringLiteral("Ctrl"))) modifiers |= cmdKey;
    if (keys.contains(QStringLiteral("Alt"))) modifiers |= optionKey;
    if (keys.contains(QStringLiteral("Shift"))) modifiers |= shiftKey;
    if (keys.contains(QStringLiteral("Win"))) modifiers |= controlKey;
    const QString& name = keys.last();
    if (name.size() == 1 && name.front() > QChar(u' ') && name.front() <= QChar(u'~')) {
        if (const auto key = printableKey(name.front(), modifiers)) return Chord{*key, modifiers};
        return {};
    }
    constexpr UInt32 functions[]{kVK_F1,kVK_F2,kVK_F3,kVK_F4,kVK_F5,kVK_F6,kVK_F7,kVK_F8,kVK_F9,kVK_F10,
        kVK_F11,kVK_F12,kVK_F13,kVK_F14,kVK_F15,kVK_F16,kVK_F17,kVK_F18,kVK_F19,kVK_F20};
    if (name.startsWith(u'F')) {
        const int index = name.mid(1).toInt();
        if (index > 0 && index <= static_cast<int>(std::size(functions))) return Chord{functions[index - 1], modifiers};
    }
    constexpr UInt32 keypad[]{kVK_ANSI_Keypad0,kVK_ANSI_Keypad1,kVK_ANSI_Keypad2,kVK_ANSI_Keypad3,kVK_ANSI_Keypad4,
        kVK_ANSI_Keypad5,kVK_ANSI_Keypad6,kVK_ANSI_Keypad7,kVK_ANSI_Keypad8,kVK_ANSI_Keypad9};
    if (name.size() == 4 && name.startsWith(u"Num") && name.back().isDigit())
        return Chord{keypad[name.back().digitValue()], modifiers};
    constexpr struct { QStringView name; UInt32 code; } special[]{
        {u"Up", kVK_UpArrow}, {u"Down", kVK_DownArrow}, {u"Left", kVK_LeftArrow}, {u"Right", kVK_RightArrow},
        {u"Enter", kVK_Return}, {u"Esc", kVK_Escape}, {u"Tab", kVK_Tab}, {u"Space", kVK_Space},
        {u"Backspace", kVK_Delete}, {u"Delete", kVK_ForwardDelete}, {u"Home", kVK_Home}, {u"End", kVK_End},
        {u"PageUp", kVK_PageUp}, {u"PageDown", kVK_PageDown}};
    for (const auto& key : special) if (key.name == name) return Chord{key.code, modifiers};
    return {};
}

QString trigger(Chord chord, const QString& key)
{
    QString text;
    if (chord.modifiers & controlKey) text += u'⌃';
    if (chord.modifiers & optionKey) text += u'⌥';
    if (chord.modifiers & shiftKey) text += u'⇧';
    if (chord.modifiers & cmdKey) text += u'⌘';
    return text + key;
}

struct Registration {
    EventHotKeyRef ref{};
    UInt32 id{};
    Registration() = default;
    Registration(const Registration&) = delete;
    Registration& operator=(const Registration&) = delete;
    ~Registration() { reset(); }

    ShortcutFailure acquire(Chord chord)
    {
        // The target is process-wide. Never reuse another backend's ID or a
        // previous generation's queued activation after suspend/rebind.
        static UInt32 sequence{};
        if (!++sequence) ++sequence;
        id = sequence;
        const auto status = RegisterEventHotKey(chord.key, chord.modifiers, {signature, id},
            GetApplicationEventTarget(), kEventHotKeyExclusive, &ref);
        if (status == noErr) return {};
        return {status == eventHotKeyExistsErr ? ShortcutError::Conflict : ShortcutError::Unavailable, status};
    }
    OSStatus reset()
    {
        if (!ref) return noErr;
        const auto status = UnregisterEventHotKey(ref);
        if (status == noErr) ref = nullptr;
        return status;
    }
};

class MacShortcut final : public GlobalShortcutBackend {
public:
    using GlobalShortcutBackend::GlobalShortcutBackend;
    ~MacShortcut() override { shutdown(); }

    void initialize() override
    {
        if (state_.initialized || stopped_) return;
        state_.initialized = true;
        if (!qGuiApp || QGuiApplication::platformName() != QStringLiteral("cocoa")) {
            state_.failure = {ShortcutError::Unsupported};
        } else {
            constexpr EventTypeSpec events[]{{kEventClassKeyboard, kEventHotKeyPressed},
                                              {kEventClassKeyboard, kEventHotKeyReleased}};
            const auto status = InstallApplicationEventHandler(handleEvent, std::size(events), events, this, &handler_);
            if (status == noErr) state_.editing = ShortcutEditing::LocalCapture;
            else state_.failure = {ShortcutError::Unavailable, status};
        }
        const QPointer<MacShortcut> life(this);
        Q_EMIT owner_.initialized();
        if (life) Q_EMIT owner_.changed();
    }

    ShortcutSnapshot snapshot() const override { return state_; }

    void bind(quint64 request, const QStringList& keys, QWindow*, GlobalShortcut::Persist persist, bool) override
    {
        if (stopped_ || !handler_) { finish(request, {ShortcutError::Unavailable}); return; }
        if (state_.suspended) { finish(request, {ShortcutError::Busy}); return; }
        const auto chord = nativeChord(keys);
        if (!chord) { finish(request, {ShortcutError::InvalidShortcut}); return; }
        const bool same = state_.registered && *chord == chord_;
        Registration candidate;
        if (!same) {
            if (auto failure = candidate.acquire(*chord)) { finish(request, failure); return; }
        }
        pending_ = request;
        const QPointer<MacShortcut> life(this);
        bool saved{};
        try { saved = !persist || persist(); } catch (...) {}
        if (!life) return;
        if (!saved || stopped_ || pending_ != request) {
            const auto status = candidate.reset();
            if (status != noErr) finish(request, {ShortcutError::RestoreFailed, status});
            else finish(request, {saved ? ShortcutError::Cancelled : ShortcutError::SaveFailed});
            return;
        }
        if (!same) {
            if (auto status = active_.reset()) { finish(request, {ShortcutError::RestoreFailed, status}); return; }
            active_.ref = std::exchange(candidate.ref, nullptr);
            active_.id = candidate.id;
            chord_ = *chord;
            pressed_ = false;
        }
        state_.registered = true;
        state_.requestedKeys = keys;
        state_.actualTrigger = trigger(*chord, keys.last());
        finish(request, {});
    }

    void cancel(quint64 request) override { if (request == pending_) pending_ = 0; }

    ShortcutFailure setCaptureActive(bool active) override
    {
        if (stopped_ || !handler_) return {ShortcutError::Unavailable};
        if (state_.suspended == active) return {};
        pressed_ = false;
        state_.suspended = active;
        ShortcutFailure result;
        if (active) {
            if (auto status = active_.reset()) result = {ShortcutError::Unavailable, status};
        } else if (!active_.ref && !state_.requestedKeys.isEmpty()) {
            result = active_.acquire(chord_);
            if (result) result.code = ShortcutError::RestoreFailed;
        }
        state_.registered = active_.ref != nullptr;
        state_.failure = result;
        Q_EMIT owner_.changed();
        return result;
    }

    void shutdown(std::function<void()> completed = {}) override
    {
        if (std::exchange(stopped_, true)) return;
        active_.reset();
        if (handler_) RemoveEventHandler(std::exchange(handler_, nullptr));
        state_.registered = false;
        state_.editing = ShortcutEditing::Unavailable;
        if (completed) completed();
    }

private:
    static OSStatus handleEvent(EventHandlerCallRef, EventRef event, void* context)
    {
        auto* self = static_cast<MacShortcut*>(context);
        EventHotKeyID key{};
        if (GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID,
                nullptr, sizeof(key), nullptr, &key) != noErr ||
            key.signature != signature || key.id != self->active_.id)
            return eventNotHandledErr;
        if (GetEventKind(event) == kEventHotKeyReleased) self->pressed_ = false;
        else if (self->state_.registered && !self->state_.suspended && !std::exchange(self->pressed_, true)) {
            QTimer::singleShot(0, self, [self, key] {
                if (!self->stopped_ && !self->state_.suspended && self->active_.ref && key.id == self->active_.id)
                    Q_EMIT self->owner_.activated({});
            });
        }
        return noErr;
    }

    void finish(quint64 request, ShortcutFailure failure)
    {
        pending_ = 0;
        state_.failure = failure;
        const QPointer<MacShortcut> life(this);
        Q_EMIT owner_.bindingFinished(request, failure);
        if (life) Q_EMIT owner_.changed();
    }

    ShortcutSnapshot state_;
    Registration active_;
    Chord chord_;
    EventHandlerRef handler_{};
    quint64 pending_{};
    bool pressed_{}, stopped_{};
};
} // namespace

std::unique_ptr<GlobalShortcutBackend> createGlobalShortcutBackend(Desktop::GlobalShortcut& owner)
{ return std::make_unique<MacShortcut>(owner); }

} // namespace HuhuCapture::Platform
