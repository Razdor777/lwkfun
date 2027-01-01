#pragma once
#include <Features/FeatureManager.hpp>
#include <Features/Events/NotifyEvent.hpp>

class Notifications : public ModuleBase<Notifications> {
public:
    enum class Position {
        TopRight,    // 0 — старые конфиги
        BottomRight, // 1 — старые конфиги; дефолт
        TopLeft,
        BottomLeft,
    };

    enum class Kind {
        On,    // модуль включён
        Off,   // модуль выключен
        Warn,  // предупреждение
        Err,   // ошибка
        Info,  // информация
    };

    BoolSetting mShowOnToggle = BoolSetting("Show on toggle", "Show a notification when a module is toggled", true);
    BoolSetting mShowOnJoin = BoolSetting("Show on join", "Show a notification when you join a server", true);
    BoolSetting mAccentGlow = BoolSetting("Glow", "Soft accent glow behind active notifications", true);
    BoolSetting mShowBadge = BoolSetting("Status Badge", "Show compact ON/OFF badge on module toggles", true);
    NumberSetting mDuration = NumberSetting("Duration", "How long toggle / join notifications stay on screen", 3.f, 1.f, 10.f, 0.5f);
    EnumSettingT<Position> mPosition = EnumSettingT<Position>("Position", "Which corner the cards appear in", Position::BottomRight, "Top Right", "Bottom Right", "Top Left", "Bottom Left");

    Notifications() : ModuleBase("Notifications", "Shows notifications on module toggle and other events", ModuleCategory::Visual, 0, true) {
        addSettings(&mShowOnToggle, &mShowOnJoin, &mAccentGlow, &mShowBadge, &mDuration, &mPosition);

        mNames = {
            {Lowercase, "notifications"},
            {LowercaseSpaced, "notifications"},
            {Normal, "Notifications"},
            {NormalSpaced, "Notifications"}
        };

        gFeatureManager->mDispatcher->listen<RenderEvent, &Notifications::onRenderEvent, nes::event_priority::VERY_LAST>(this);
    }

    void onEnable() override;
    void onDisable() override;
    void onRenderEvent(class RenderEvent& event);
    void onModuleStateChange(ModuleStateChangeEvent& event);
    void onConnectionRequestEvent(class ConnectionRequestEvent& event);
    void onNotifyEvent(class NotifyEvent& event);

private:
    struct Entry {
        std::string title;
        std::string subtitle;
        Kind        kind = Kind::Info;
        float       duration = 3.f;
        float       life = 0.f;
        float       width = 0.f;
        float       titleW = 0.f;
        float       subtitleW = 0.f;
        float       currentY = -1.f;  // плавная интерполяция позиции в стопке
        float       pulse = 0.f;      // короткая вспышка при повторе события
        int         repeatCount = 1;  // счётчик повторов (x2, x3...)
    };

    std::vector<Entry> mEntries;

    void push(std::string title, Kind kind, float duration, std::string subtitle = {});
};
