#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/CCDirector.hpp>

using namespace geode::prelude;

// --- HOOK 1: Custom frame pacing ---
class $modify(MyCCDirector, CCDirector) {
    void drawScene() {
        static bool wasCustomPacingEnabled = false;
        static int appliedTargetFPS = 0;

        auto mod = Mod::get();
#if defined(GEODE_IS_WINDOWS) || defined(GEODE_IS_MACOS)
        static bool hasAppliedVSync = false;
        static bool appliedVSync = false;
        bool vsyncEnabled = mod->getSettingValue<bool>("enable-vsync");
        if (!hasAppliedVSync || vsyncEnabled != appliedVSync) {
            PlatformToolbox::toggleVerticalSync(vsyncEnabled);
            appliedVSync = vsyncEnabled;
            hasAppliedVSync = true;
        }
#endif

        bool customPacingEnabled = mod->getSettingValue<bool>("custom-vsync");
        if (customPacingEnabled) {
            int targetFPS = mod->getSettingValue<int>("target-fps");
            if (!wasCustomPacingEnabled || targetFPS != appliedTargetFPS) {
                CCDirector::sharedDirector()->setAnimationInterval(1.0 / targetFPS);
                appliedTargetFPS = targetFPS;
            }
        } else if (wasCustomPacingEnabled) {
            CCDirector::sharedDirector()->setAnimationInterval(1.0 / 60.0);
            appliedTargetFPS = 0;
        }
        wasCustomPacingEnabled = customPacingEnabled;
        CCDirector::drawScene();
    }
};

// --- HOOK 2: Captura de Inputs ---
class $modify(MyGJBaseGameLayer, GJBaseGameLayer) {
    void handleButton(bool isPush, int button, bool isPlayer1) {
        if (Mod::get()->getSettingValue<bool>("enable-cbf")) {
            auto* player = isPlayer1 ? m_player1 : m_player2;
            if (player) {
                if (isPush) {
                    player->pushButton(static_cast<PlayerButton>(button));
                } else {
                    player->releaseButton(static_cast<PlayerButton>(button));
                }
                return;
            }
        }
        GJBaseGameLayer::handleButton(isPush, button, isPlayer1);
    }

    float getModifiedDelta(float dt) {
        float original = GJBaseGameLayer::getModifiedDelta(dt);
        
        #ifdef GEODE_IS_WINDOWS
        if (Mod::get()->getSettingValue<bool>("enable-physics-bypass")) {
            return CCDirector::sharedDirector()->getActualDeltaTime();
        }
        #endif
        
        return original;
    }
};

class $modify(MyPlayerObject, PlayerObject) {
    void update(float dt) {
        constexpr float correction = 1.02f;
        bool correctionEnabled =
            Mod::get()->getSettingValue<bool>("enable-60hz-vertical-correction");
        bool isSixtyHzFrame = dt >= 0.015f && dt <= 0.0185f;

        if (!correctionEnabled || !isSixtyHzFrame || (!m_isShip && !m_isDart)) {
            PlayerObject::update(dt);
            return;
        }

        float previousY = getPositionY();
        PlayerObject::update(dt);

        float verticalDelta = getPositionY() - previousY;
        if (verticalDelta > 0.0f) {
            setPositionY(previousY + verticalDelta / correction);
        } else if (verticalDelta < 0.0f) {
            setPositionY(previousY + verticalDelta * correction);
        }
    }
};
