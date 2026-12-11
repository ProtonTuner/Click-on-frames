#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <queue>

using namespace geode::prelude;

// Estructura para guardar el clic
struct InputEvent {
    bool isPush;
    int button;
    bool isPlayer1;
};

// Cola global de inputs
std::queue<InputEvent> inputQueue;

// --- HOOK 1: Custom frame pacing ---
class $modify(MyCCDirector, CCDirector) {
    void drawScene() {
        static bool wasCustomPacingEnabled = false;
        static int appliedTargetFPS = 0;

        auto mod = Mod::get();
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
            inputQueue.push({isPush, button, isPlayer1});
            return; 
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

// --- HOOK 3: Inyección en la Física ---
class $modify(MyPlayerObject, PlayerObject) {
    void update(float dt) {
        if (Mod::get()->getSettingValue<bool>("enable-cbf") && !inputQueue.empty() &&
            inputQueue.front().isPlayer1 == this->isPlayer1()) {
            InputEvent ev = inputQueue.front();
            inputQueue.pop();
            
            if (ev.isPush) {
                this->pushButton((PlayerButton)ev.button);
            } else {
                this->releaseButton((PlayerButton)ev.button);
            }
        }
        PlayerObject::update(dt);
    }
};
