#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <queue>
#include <chrono>

using namespace geode::prelude;

// Estructura para guardar el clic
struct InputEvent {
    bool isPush;
    int button;
    double timestamp; 
};

// Cola global de inputs
std::queue<InputEvent> inputQueue;

// --- HOOK 1: VSync y Control de FPS ---
class $modify(MyCCDirector, CCDirector) {
    void drawScene() {
        // Si el VSync personalizado está activo, controlamos el framerate
        if (Mod::get()->getSettingValue<bool>("custom-vsync")) {
            // Aquí iría la lógica de espera (sleep) para sincronizar con el monitor
            // Por ahora, un placeholder para que no rompa nada
        }
        CCDirector::drawScene();
    }
};

// --- HOOK 2: Captura de Inputs ---
class $modify(MyGJBaseGameLayer, GJBaseGameLayer) {
    void queueButton(int button, bool isPush, bool isPlayer2) {
        if (Mod::get()->getSettingValue<bool>("enable-cbf")) {
            auto now = std::chrono::high_resolution_clock::now();
            double currentTime = std::chrono::duration<double>(now.time_since_epoch()).count();
            
            inputQueue.push({isPush, button, currentTime});
            return; 
        }
        GJBaseGameLayer::queueButton(button, isPush, isPlayer2);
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
        if (Mod::get()->getSettingValue<bool>("enable-cbf") && !inputQueue.empty()) {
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
