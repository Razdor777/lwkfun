#pragma once
#include <Features/Modules/Module.hpp>
#include <SDK/Minecraft/Network/Packets/PlayerAuthInputPacket.hpp>

class PacketOutEvent;

class Criticals : public ModuleBase<Criticals> {
public:
    // Native — не фейковые пакеты, а патч самой игры: ванильные проверки
    // «можно ли крит» перестают отсекать удар. Работает только если в бинарнике
    // нашлась ожидаемая цепочка переходов (см. Utils/MiscUtils/CritPatchUtils.hpp).
    enum class Mode { PocketMine, AuthInput, Native, Nukkit, Hive };
    enum class AnimationState { START, MID_AIR, MID_AIR2, LANDING, FINISHED };

    EnumSettingT<Mode> mMode = EnumSettingT<Mode>(
        "Mode", "How to get criticals", Mode::PocketMine, "PocketMine", "AuthInput", "Native", "Nukkit", "Hive");
    NumberSetting mHeight = NumberSetting(
        "Height", "Fake jump height (PMMP ~0.1, AuthInput try 0.1-0.42)", 0.1f, 0.01f, 0.5f, 0.01f);
    BoolSetting mOnlyOnGround = BoolSetting(
        "Only On Ground", "Send only when you are standing on the ground", true);

    // Hive mode settings
    BoolSetting mVelocity = BoolSetting(
        "Use Velocity", "Whether to use velocity change", true);
    BoolSetting mPositionChange = BoolSetting(
        "Position Change", "Whether to change pos", true);
    BoolSetting mBiggerPositionChange = BoolSetting(
        "Bigger Position Change", "Whether to change more pos", true);
    BoolSetting mSendJumping = BoolSetting(
        "Send Jumping", "Whether to send jumping", true);
    BoolSetting mOffSprint = BoolSetting(
        "Disable Sprint", "Whether to disable sprint", true);
    NumberSetting mPositionChangePercent = NumberSetting(
        "Position Change Percent", "Changes delta", 1.5f, 0.0f, 2.0f, 0.05f);

    Criticals() : ModuleBase("Criticals", "Always deal critical hits", ModuleCategory::Combat, 0, false,
        {
            {Lowercase,       "criticals"},
            {LowercaseSpaced, "criticals"},
            {Normal,          "Criticals"},
            {NormalSpaced,    "Criticals"}
        })
    {
        addSettings(
            &mMode,
            &mHeight,
            &mOnlyOnGround,
            &mVelocity,
            &mPositionChange,
            &mBiggerPositionChange,
            &mSendJumping,
            &mOffSprint,
            &mPositionChangePercent
        );

        VISIBILITY_CONDITION(mHeight, mMode.mValue == Mode::PocketMine || mMode.mValue == Mode::AuthInput);
        VISIBILITY_CONDITION(mOnlyOnGround, mMode.mValue == Mode::PocketMine || mMode.mValue == Mode::AuthInput);

        VISIBILITY_CONDITION(mVelocity, mMode.mValue == Mode::Hive);
        VISIBILITY_CONDITION(mPositionChange, mMode.mValue == Mode::Hive);
        VISIBILITY_CONDITION(mBiggerPositionChange, mMode.mValue == Mode::Hive);
        VISIBILITY_CONDITION(mSendJumping, mMode.mValue == Mode::Hive);
        VISIBILITY_CONDITION(mOffSprint, mMode.mValue == Mode::Hive);
        VISIBILITY_CONDITION(mPositionChangePercent, mMode.mValue == Mode::Hive);
    }

    void onEnable() override;
    void onDisable() override;
    void onPacketOutEvent(PacketOutEvent& event);

    std::string getSettingDisplay() override {
        return mMode.mValues[mMode.as<int>()];
    }

private:
    // Снимок последнего настоящего PlayerAuthInput
    struct AuthSnapshot {
        bool                valid = false;
        glm::vec2           rot{};
        glm::vec3           pos{};
        float               headRot = 0.f;
        glm::vec2           interactRots{};
        glm::vec2           cameraOrientation{};
        InputMode           inputMode = InputMode::Mouse;
        ClientPlayMode      playMode = ClientPlayMode::Normal;
        NewInteractionModel interaction = NewInteractionModel::Touch;
        int64_t             tick = 0;
        uint64_t            predictedVehicle = 0;
    } mSnap;

    bool    mSending = false;      // защита от рекурсии (ловим свои же пакеты)
    int64_t mLastFakeTick = -1;    // чтобы не слать фейки несколько раз за один тик

    // Nukkit / Hive state
    float          mOffsetY = 0.0f;
    AnimationState mAnimationState = AnimationState::START;

    static constexpr float mJumpPositions[4] = {
        0.0f,
        0.8200100660324097f - 0.6200100183486938f,
        0.741610050201416f - 0.6200100183486938f,
        0.0f
    };
    static constexpr float mJumpPositionsMini[4] = { 0.0f, 0.02f, 0.01f, 0.0f };
    static constexpr float mJumpVelocities[4] = {
        -0.07840000092983246f,
        -0.07840000092983246f,
        -0.1552319973707199f,
        -0.07840000092983246f
    };

    void sendFake(float yOffset, float yDelta, AuthInputAction flags);
    void applyNative();
};
