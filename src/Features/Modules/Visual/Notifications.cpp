//
// Notifications — современный стеклянный toast-дизайн с плавным стэкингом,
// мягкой тенью, цветовыми акцентами по типу события, компактным бейджем
// ON/OFF, счётчиком повторов и тонкой светящейся полосой времени у нижнего края.
//

#include "Notifications.hpp"

#include <Features/Events/ConnectionRequestEvent.hpp>
#include <Features/Events/NotifyEvent.hpp>
#include <Features/Events/RenderEvent.hpp>
#include <Utils/FontHelper.hpp>
#include <Utils/MiscUtils/ColorUtils.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace NotificationsImpl
{
    constexpr float kPadLeft    = 13.f;
    constexpr float kPadRight   = 13.f;
    constexpr float kPadY       = 9.f;
    constexpr float kIconBox    = 24.f;
    constexpr float kIconGap    = 10.f;
    constexpr float kBadgeGap   = 12.f;
    constexpr float kCardGap    = 8.f;
    constexpr float kMargin     = 16.f;
    constexpr float kRounding   = 10.f;
    constexpr float kInTime     = 0.28f;
    constexpr float kOutTime    = 0.22f;
    constexpr float kTitleSize  = 14.f;
    constexpr float kSubSize    = 11.5f;
    constexpr float kBadgeSize  = 10.f;
    constexpr float kLineGap    = 2.f;
    constexpr float kBarH       = 2.2f;
    constexpr float kMinWidth   = 176.f;
    constexpr float kMaxWidth   = 420.f;
    constexpr int   kMaxVisible = 6;
    constexpr size_t kMaxStored = 16;

    ImU32 rgba(int r, int g, int b, float a)
    {
        return IM_COL32(r, g, b, static_cast<int>(std::clamp(a, 0.f, 1.f) * 255.f));
    }

    ImU32 withAlpha(const ImColor& c, float a)
    {
        return IM_COL32(static_cast<int>(std::clamp(c.Value.x, 0.f, 1.f) * 255.f),
                        static_cast<int>(std::clamp(c.Value.y, 0.f, 1.f) * 255.f),
                        static_cast<int>(std::clamp(c.Value.z, 0.f, 1.f) * 255.f),
                        static_cast<int>(std::clamp(a, 0.f, 1.f) * 255.f));
    }

    ImColor accentFor(Notifications::Kind kind, float seed)
    {
        switch (kind)
        {
            case Notifications::Kind::On:
                return ColorUtils::getStaticAccentColor(seed);
            case Notifications::Kind::Off:
                return ImColor(138, 146, 162, 255);
            case Notifications::Kind::Warn:
                return ImColor(255, 186, 66, 255);
            case Notifications::Kind::Err:
                return ImColor(255, 86, 102, 255);
            case Notifications::Kind::Info:
            default:
                return ImColor(92, 182, 255, 255);
        }
    }

    void drawIcon(ImDrawList* dl, Notifications::Kind kind, ImVec2 c, float s, ImU32 col)
    {
        const float th = 1.9f;
        switch (kind)
        {
            case Notifications::Kind::On:
            {
                // Чёткая галочка
                const ImVec2 p0(c.x - s * 0.56f, c.y + s * 0.04f);
                const ImVec2 p1(c.x - s * 0.14f, c.y + s * 0.46f);
                const ImVec2 p2(c.x + s * 0.60f, c.y - s * 0.42f);
                dl->AddLine(p0, p1, col, th + 0.15f);
                dl->AddLine(p1, p2, col, th + 0.15f);
                break;
            }
            case Notifications::Kind::Off:
            {
                // Минималистичное кольцо питания / «выкл»
                dl->AddCircle(c, s * 0.52f, col, 20, th - 0.1f);
                dl->AddLine({ c.x - s * 0.28f, c.y }, { c.x + s * 0.28f, c.y }, col, th - 0.1f);
                break;
            }
            case Notifications::Kind::Warn:
            {
                // Сглаженный треугольник с восклицанием
                const ImVec2 top(c.x, c.y - s * 0.62f);
                const ImVec2 bl(c.x - s * 0.64f, c.y + s * 0.54f);
                const ImVec2 br(c.x + s * 0.64f, c.y + s * 0.54f);
                const ImVec2 tri[3] = { top, br, bl };
                dl->AddPolyline(tri, 3, col, ImDrawFlags_Closed, th - 0.15f);
                dl->AddLine({ c.x, c.y - s * 0.20f }, { c.x, c.y + s * 0.18f }, col, th);
                dl->AddCircleFilled({ c.x, c.y + s * 0.36f }, 1.25f, col, 8);
                break;
            }
            case Notifications::Kind::Err:
            {
                // Чистый крестик
                const float d = s * 0.42f;
                dl->AddLine({ c.x - d, c.y - d }, { c.x + d, c.y + d }, col, th + 0.1f);
                dl->AddLine({ c.x + d, c.y - d }, { c.x - d, c.y + d }, col, th + 0.1f);
                break;
            }
            case Notifications::Kind::Info:
            default:
            {
                // Иконка «i»
                dl->AddCircleFilled({ c.x, c.y - s * 0.34f }, 1.4f, col, 10);
                dl->AddLine({ c.x, c.y - s * 0.04f }, { c.x, c.y + s * 0.46f }, col, th);
                break;
            }
        }
    }

    bool isMcCodeChar(unsigned char c)
    {
        if (c >= '0' && c <= '9') return true;
        const unsigned char lower = (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c + 32) : c;
        if (lower >= 'a' && lower <= 'f') return true;
        return lower == 'k' || lower == 'l' || lower == 'm' || lower == 'n' || lower == 'o' || lower == 'r';
    }

    std::string cleanText(const std::string& src)
    {
        std::string out;
        out.reserve(src.size());

        for (size_t i = 0; i < src.size(); )
        {
            const unsigned char c = static_cast<unsigned char>(src[i]);

            if (c == 0xC2 && i + 1 < src.size() && static_cast<unsigned char>(src[i + 1]) == 0xA7)
            {
                i += 2;
                if (i < src.size() && isMcCodeChar(static_cast<unsigned char>(src[i]))) i += 1;
                continue;
            }
            if (c == 0xA7 && (i == 0 || static_cast<unsigned char>(src[i - 1]) < 0xC0))
            {
                i += 1;
                if (i < src.size() && isMcCodeChar(static_cast<unsigned char>(src[i]))) i += 1;
                continue;
            }
            if (c < 0x20 && c != '\t') { i += 1; continue; }

            out += src[i++];
        }

        std::string trimmed;
        trimmed.reserve(out.size());
        bool lastSpace = true;
        for (char ch : out)
        {
            const bool isSpace = (ch == ' ' || ch == '\t');
            if (isSpace) { if (!lastSpace) trimmed += ' '; }
            else         { trimmed += ch; }
            lastSpace = isSpace;
        }
        while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
        return trimmed;
    }

    float easeOutCubic(float t)
    {
        t = std::clamp(t, 0.f, 1.f);
        const float inv = 1.f - t;
        return 1.f - inv * inv * inv;
    }

    float easeOutExpo(float t)
    {
        t = std::clamp(t, 0.f, 1.f);
        return t >= 1.f ? 1.f : 1.f - std::pow(2.f, -10.f * t);
    }

    float easeInCubic(float t)
    {
        t = std::clamp(t, 0.f, 1.f);
        return t * t * t;
    }
}

void Notifications::onEnable()
{
    gFeatureManager->mDispatcher->listen<NotifyEvent,            &Notifications::onNotifyEvent>(this);
    gFeatureManager->mDispatcher->listen<ModuleStateChangeEvent, &Notifications::onModuleStateChange>(this);
    gFeatureManager->mDispatcher->listen<ConnectionRequestEvent, &Notifications::onConnectionRequestEvent>(this);
}

void Notifications::onDisable()
{
    gFeatureManager->mDispatcher->deafen<NotifyEvent,            &Notifications::onNotifyEvent>(this);
    gFeatureManager->mDispatcher->deafen<ModuleStateChangeEvent, &Notifications::onModuleStateChange>(this);
    gFeatureManager->mDispatcher->deafen<ConnectionRequestEvent, &Notifications::onConnectionRequestEvent>(this);

    mEntries.clear();
}

void Notifications::push(std::string title, Kind kind, float duration, std::string subtitle)
{
    using namespace NotificationsImpl;

    Entry entry;
    entry.title    = cleanText(title);
    entry.subtitle = cleanText(subtitle);
    if (entry.title.empty() && entry.subtitle.empty()) return;
    if (entry.title.empty()) std::swap(entry.title, entry.subtitle);

    entry.kind     = kind;
    entry.duration = std::clamp(duration, 0.5f, 60.f);

    // Если такое же уведомление уже на экране — не дёргаем карточку,
    // а обновляем таймер, пульсируем и увеличиваем счётчик повторов.
    const auto same = std::find_if(mEntries.begin(), mEntries.end(), [&](const Entry& e)
    {
        return e.title == entry.title && e.subtitle == entry.subtitle && e.kind == entry.kind &&
               e.life < e.duration;
    });
    if (same != mEntries.end())
    {
        same->life = (std::min)(same->life, kInTime); // не проигрываем въезд заново
        same->duration = entry.duration;
        same->pulse = 1.f;
        same->repeatCount = (std::min)(same->repeatCount + 1, 99);
        // Переносим наверх/к углу, сохраняя текущую Y для плавного перелёта.
        Entry moved = std::move(*same);
        mEntries.erase(same);
        mEntries.push_back(std::move(moved));
        return;
    }

    mEntries.push_back(std::move(entry));

    while (mEntries.size() > kMaxStored)
        mEntries.erase(mEntries.begin());
}

void Notifications::onRenderEvent(RenderEvent& event)
{
    using namespace NotificationsImpl;

    ImDrawList* drawList = ImGui::GetBackgroundDrawList();
    if (!drawList) return;

    const float  delta  = std::clamp(ImGui::GetIO().DeltaTime, 0.0001f, 0.1f);
    const ImVec2 screen = ImGui::GetIO().DisplaySize;

    for (auto& entry : mEntries)
    {
        entry.life += delta;
        if (entry.pulse > 0.f)
            entry.pulse = (std::max)(0.f, entry.pulse - delta * 3.2f);
    }

    std::erase_if(mEntries, [](const Entry& entry)
    {
        return entry.life > entry.duration + kOutTime;
    });

    if (mEntries.empty()) return;

    FontHelper::pushPrefFont(false);
    ImFont* font = ImGui::GetFont();
    if (!font)
    {
        ImGui::PopFont();
        return;
    }

    const float titleH = font->CalcTextSizeA(kTitleSize, FLT_MAX, 0.f, "Ag").y;
    const float subH   = font->CalcTextSizeA(kSubSize,   FLT_MAX, 0.f, "Ag").y;
    const float badgeH = font->CalcTextSizeA(kBadgeSize, FLT_MAX, 0.f, "ON").y;

    const bool fromBottom = mPosition.mValue == Position::BottomRight ||
                            mPosition.mValue == Position::BottomLeft;
    const bool fromRight  = mPosition.mValue == Position::BottomRight ||
                            mPosition.mValue == Position::TopRight;
    const bool wantGlow   = mAccentGlow.mValue;
    const bool wantBadge  = mShowBadge.mValue;

    float cursorY = fromBottom ? (screen.y - kMargin) : kMargin;
    int   drawn   = 0;

    for (auto it = mEntries.rbegin(); it != mEntries.rend() && drawn < kMaxVisible; ++it, ++drawn)
    {
        Entry& entry = *it;

        const bool hasSub = !entry.subtitle.empty();
        const bool isToggle = (entry.kind == Kind::On || entry.kind == Kind::Off);
        const bool showBadge = wantBadge && isToggle && !hasSub;
        const bool showRepeat = entry.repeatCount > 1;

        const char* badgeText = (entry.kind == Kind::On) ? "ON" : "OFF";
        std::string repeatText = showRepeat ? ("x" + std::to_string(entry.repeatCount)) : std::string();

        const float textH = titleH + (hasSub ? (kLineGap + subH) : 0.f);
        const float bodyH = (std::max)(textH, kIconBox);
        const float cardH = kPadY * 2.f + bodyH + kBarH;

        const float badgeTextW = showBadge
            ? font->CalcTextSizeA(kBadgeSize, FLT_MAX, 0.f, badgeText).x : 0.f;
        const float badgeW = showBadge ? (badgeTextW + 12.f) : 0.f;
        const float repeatW = showRepeat
            ? (font->CalcTextSizeA(kBadgeSize, FLT_MAX, 0.f, repeatText.c_str()).x + 10.f) : 0.f;
        const float rightExtras = (showBadge ? (kBadgeGap + badgeW) : 0.f) +
                                  (showRepeat ? (6.f + repeatW) : 0.f);

        if (entry.width <= 0.f)
        {
            entry.titleW    = font->CalcTextSizeA(kTitleSize, FLT_MAX, 0.f, entry.title.c_str()).x;
            entry.subtitleW = hasSub
                ? font->CalcTextSizeA(kSubSize, FLT_MAX, 0.f, entry.subtitle.c_str()).x
                : 0.f;
        }
        const float content = (std::max)(entry.titleW, entry.subtitleW);
        const float want    = kPadLeft + kIconBox + kIconGap + content + rightExtras + kPadRight;
        const float cardW   = std::clamp(want, kMinWidth,
                                         (std::min)(kMaxWidth, screen.x - kMargin * 2.f));
        entry.width = cardW;

        const float targetY = fromBottom ? (cursorY - cardH) : cursorY;
        cursorY = fromBottom ? (targetY - kCardGap) : (targetY + cardH + kCardGap);

        // Плавная интерполяция вертикальной позиции в стопке
        if (entry.currentY < 0.f)
            entry.currentY = targetY + (fromBottom ? 12.f : -12.f);
        const float yLerp = 1.f - std::exp(-delta * 14.f);
        entry.currentY += (targetY - entry.currentY) * yLerp;

        // Анимации входа / выхода
        const float inT     = std::clamp(entry.life / kInTime, 0.f, 1.f);
        const float outT    = entry.life > entry.duration
            ? std::clamp((entry.life - entry.duration) / kOutTime, 0.f, 1.f)
            : 0.f;
        const float easeIn  = easeOutExpo(inT);
        const float easeOut = easeInCubic(outT);
        const float alpha   = std::clamp(easeOutCubic(inT * 1.6f) * (1.f - easeOut), 0.f, 1.f);
        if (alpha <= 0.01f) continue;

        const float slideDist = cardW + kMargin + 16.f;
        const float offsetX   = (slideDist * (1.f - easeIn) + (cardW * 0.45f + kMargin) * easeOut)
                                * (fromRight ? 1.f : -1.f);
        const float baseX     = fromRight ? (screen.x - kMargin - cardW) : kMargin;
        const float x         = baseX + offsetX;
        const float y         = entry.currentY;

        const ImVec2 min(x, y);
        const ImVec2 max(x + cardW, y + cardH);

        const ImColor accent = accentFor(entry.kind, y * 1.2f);
        const float   pulseBoost = entry.pulse * 0.22f;

        // 1) Мягкая тень под карточкой + деликатное свечение акцента
        drawList->AddShadowRect(min, max, rgba(0, 0, 0, 0.48f * alpha),
                                20.f, { 0.f, 4.f }, 0, kRounding);
        if (wantGlow && entry.kind != Kind::Off)
        {
            drawList->AddShadowRect(min, max,
                                    withAlpha(accent, (0.16f + pulseBoost) * alpha),
                                    22.f, { 0.f, 0.f }, 0, kRounding);
        }

        // 2) Полупрозрачное тёмное стекло с лёгким верхним бликом
        drawList->AddRectFilled(min, max, rgba(13, 15, 21, 0.88f * alpha), kRounding);
        drawList->AddRectFilled(min, { max.x, min.y + cardH * 0.48f },
                                rgba(255, 255, 255, (0.032f + pulseBoost * 0.25f) * alpha),
                                kRounding, ImDrawFlags_RoundCornersTop);

        // Тонкий градиент-подсветка у левого края под иконкой
        const float tintW = (std::min)(cardW * 0.42f, 110.f);
        drawList->PushClipRect(min, max, true);
        drawList->AddRectFilledMultiColor(
            min, { min.x + tintW, max.y },
            withAlpha(accent, (0.14f + pulseBoost * 0.5f) * alpha),
            withAlpha(accent, 0.f),
            withAlpha(accent, 0.f),
            withAlpha(accent, (0.08f + pulseBoost * 0.35f) * alpha));
        drawList->PopClipRect();

        // 3) Деликатная стеклянная рамка 1px
        drawList->AddRect(min, max,
                          rgba(255, 255, 255, (0.09f + pulseBoost * 0.3f) * alpha),
                          kRounding, 0, 1.f);
        drawList->AddRect({ min.x + 1.f, min.y + 1.f }, { max.x - 1.f, max.y - 1.f },
                          withAlpha(accent, (0.08f + pulseBoost * 0.35f) * alpha),
                          kRounding - 1.f, 0, 1.f);

        // 4) Вертикальная светящаяся полоска-индикатор слева
        const float barPadV = 9.f;
        const ImVec2 indMin(min.x + 3.5f, min.y + barPadV);
        const ImVec2 indMax(min.x + 6.f,  max.y - barPadV - kBarH * 0.5f);
        drawList->AddRectFilled(indMin, indMax, withAlpha(accent, 0.92f * alpha), 2.f);

        // 5) Компактный квадратик-бейдж с векторной иконкой
        const float contentTop = min.y + kPadY;
        const ImVec2 iconMin(min.x + kPadLeft, contentTop + (bodyH - kIconBox) * 0.5f);
        const ImVec2 iconMax(iconMin.x + kIconBox, iconMin.y + kIconBox);
        const ImVec2 iconCenter((iconMin.x + iconMax.x) * 0.5f, (iconMin.y + iconMax.y) * 0.5f);
        drawList->AddRectFilled(iconMin, iconMax,
                                withAlpha(accent, (0.14f + pulseBoost * 0.45f) * alpha), 7.f);
        drawList->AddRect(iconMin, iconMax,
                          withAlpha(accent, (0.32f + pulseBoost * 0.5f) * alpha), 7.f, 0, 1.f);
        drawIcon(drawList, entry.kind, iconCenter, 10.f, withAlpha(accent, 0.98f * alpha));

        // 6) Заголовок и подпись
        const float textX   = iconMax.x + kIconGap;
        const float textTop = contentTop + (bodyH - textH) * 0.5f;
        const float maxTextW = cardW - (textX - x) - rightExtras - kPadRight;

        drawList->PushClipRect({ textX, min.y }, { textX + (std::max)(maxTextW, 10.f), max.y }, true);
        drawList->AddText(font, kTitleSize, { textX, textTop },
                          rgba(245, 247, 252, alpha), entry.title.c_str());
        if (hasSub)
            drawList->AddText(font, kSubSize, { textX, textTop + titleH + kLineGap },
                              rgba(162, 170, 186, 0.92f * alpha), entry.subtitle.c_str());
        drawList->PopClipRect();

        // 7) Правые бейджи: счётчик повторов и/или ON/OFF
        float rightCursor = max.x - kPadRight;
        const float badgeHBox = badgeH + 6.f;
        const float badgeTop  = contentTop + (bodyH - badgeHBox) * 0.5f;

        if (showBadge)
        {
            const ImVec2 bMin(rightCursor - badgeW, badgeTop);
            const ImVec2 bMax(rightCursor, badgeTop + badgeHBox);
            drawList->AddRectFilled(bMin, bMax, withAlpha(accent, 0.16f * alpha), 5.f);
            drawList->AddRect(bMin, bMax, withAlpha(accent, 0.34f * alpha), 5.f, 0, 1.f);
            drawList->AddText(font, kBadgeSize, { bMin.x + 6.f, bMin.y + 3.f },
                              withAlpha(accent, 0.98f * alpha), badgeText);
            rightCursor = bMin.x - 6.f;
        }
        if (showRepeat)
        {
            const ImVec2 rMin(rightCursor - repeatW, badgeTop);
            const ImVec2 rMax(rightCursor, badgeTop + badgeHBox);
            drawList->AddRectFilled(rMin, rMax, rgba(255, 255, 255, 0.08f * alpha), 5.f);
            drawList->AddRect(rMin, rMax, rgba(255, 255, 255, 0.14f * alpha), 5.f, 0, 1.f);
            drawList->AddText(font, kBadgeSize, { rMin.x + 5.f, rMin.y + 3.f },
                              rgba(220, 226, 238, 0.92f * alpha), repeatText.c_str());
        }

        // 8) Тонкая полоса оставшегося времени, аккуратно вписанная по нижнему краю
        const float remain = std::clamp(1.f - entry.life / (std::max)(entry.duration, 0.001f), 0.f, 1.f);
        if (remain > 0.005f && outT < 0.95f)
        {
            drawList->PushClipRect(min, max, true);
            const float progY0 = max.y - kBarH;
            drawList->AddRectFilled({ min.x, progY0 }, { max.x, max.y },
                                    rgba(255, 255, 255, 0.06f * alpha));
            const float fillW = cardW * remain;
            const ImColor tipCol = ColorUtils::lighten(accent, 0.22f);
            drawList->AddRectFilledMultiColor(
                { min.x, progY0 }, { min.x + fillW, max.y },
                withAlpha(accent, 0.78f * alpha),
                withAlpha(tipCol, 0.98f * alpha),
                withAlpha(tipCol, 0.98f * alpha),
                withAlpha(accent, 0.78f * alpha));
            drawList->PopClipRect();
        }
    }

    ImGui::PopFont();
}

void Notifications::onModuleStateChange(ModuleStateChangeEvent& event)
{
    if (event.isCancelled() || !mShowOnToggle.mValue) return;
    if (!event.mModule) return;

    push(event.mModule->getName(),
         event.mEnabled ? Kind::On : Kind::Off,
         mDuration.mValue);
}

void Notifications::onConnectionRequestEvent(ConnectionRequestEvent& event)
{
    if (!mShowOnJoin.mValue) return;
    if (!event.mServerAddress) return;

    push("Connecting", Kind::Info, mDuration.mValue, *event.mServerAddress);
}

void Notifications::onNotifyEvent(NotifyEvent& event)
{
    const Notification& notification = event.mNotification;

    Kind kind = Kind::Info;
    if (notification.mType == Notification::Type::Warning) kind = Kind::Warn;
    else if (notification.mType == Notification::Type::Error) kind = Kind::Err;

    std::string title = notification.mMessage;
    std::string subtitle;

    if (kind == Kind::Info)
    {
        constexpr const char* kEnabled  = " enabled";
        constexpr const char* kDisabled = " disabled";

        const std::string clean = NotificationsImpl::cleanText(title);
        const size_t enabledLen  = 8;
        const size_t disabledLen = 9;

        if (clean.size() > enabledLen &&
            clean.compare(clean.size() - enabledLen, enabledLen, kEnabled) == 0)
        {
            title = clean.substr(0, clean.size() - enabledLen);
            kind  = Kind::On;
        }
        else if (clean.size() > disabledLen &&
                 clean.compare(clean.size() - disabledLen, disabledLen, kDisabled) == 0)
        {
            title = clean.substr(0, clean.size() - disabledLen);
            kind  = Kind::Off;
        }
    }

    push(title, kind, std::clamp(notification.mDuration, 0.5f, 60.f), subtitle);
}
