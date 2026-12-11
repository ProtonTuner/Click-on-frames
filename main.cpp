#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <cmath>
#include <cstdint>
#include <deque>
#include <set>
#include <string>
#include <unordered_map>

using namespace geode::prelude;

namespace {
struct InputDebugState {
    uint64_t frame = 0;
    float delta = 0.0f;
    std::set<int> player1Buttons;
    std::set<int> player2Buttons;
    std::deque<std::string> events;
    CCLabelBMFont* label = nullptr;
    bool labelCreationFailed = false;
};

std::unordered_map<GJBaseGameLayer*, InputDebugState> inputDebugStates;

std::string formatButtons(std::set<int> const& buttons) {
    if (buttons.empty()) {
        return "none";
    }

    std::string result;
    for (int button : buttons) {
        if (!result.empty()) {
            result += ", ";
        }
        result += std::to_string(button);
    }
    return result;
}

void refreshInputDebugOverlay(InputDebugState& state) {
    if (!state.label) {
        auto* scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene) {
            return;
        }

        state.label = CCLabelBMFont::create("", "bigFont.fnt");
        if (!state.label) {
            if (!state.labelCreationFailed) {
                log::warn("Could not create the input debug overlay label");
                state.labelCreationFailed = true;
            }
            return;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        state.label->setAnchorPoint(CCPoint(0.0f, 1.0f));
        state.label->setPosition(CCPoint(12.0f, winSize.height - 12.0f));
        state.label->setScale(0.35f);
        state.label->setColor({120, 255, 170});
        scene->addChild(state.label, 9999);
    }

    auto winSize = CCDirector::sharedDirector()->getWinSize();
    state.label->setPosition(CCPoint(12.0f, winSize.height - 12.0f));

    std::string text = "INPUT DEV MODE\n";
    text += "Frame " + std::to_string(state.frame);
    text += "  dt " + std::to_string(state.delta) + "\n";
    text += "P1 held: " + formatButtons(state.player1Buttons) + "\n";
    text += "P2 held: " + formatButtons(state.player2Buttons);
    for (auto const& event : state.events) {
        text += "\n" + event;
    }
    state.label->setString(text.c_str());
}

void recordInputDebugEvent(
    GJBaseGameLayer* layer,
    bool isPush,
    int button,
    bool isPlayer1
) {
    auto& state = inputDebugStates[layer];
    auto& heldButtons = isPlayer1 ? state.player1Buttons : state.player2Buttons;
    if (isPush) {
        heldButtons.insert(button);
    } else {
        heldButtons.erase(button);
    }

    std::string event = "F" + std::to_string(state.frame);
    event += isPlayer1 ? " P1" : " P2";
    event += " B" + std::to_string(button);
    event += isPush ? " DOWN" : " UP";
    state.events.push_back(event);
    if (state.events.size() > 8) {
        state.events.pop_front();
    }
    refreshInputDebugOverlay(state);
}

void clearInputDebugState(GJBaseGameLayer* layer) {
    auto it = inputDebugStates.find(layer);
    if (it == inputDebugStates.end()) {
        return;
    }

    if (it->second.label && it->second.label->getParent()) {
        it->second.label->removeFromParentAndCleanup(true);
    }
    inputDebugStates.erase(it);
}
}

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
    void update(float dt) {
        auto mod = Mod::get();
        bool inputDevMode = mod->getSettingValue<bool>("input-dev-mode");
        bool highRatePhysicsEnabled =
            mod->getSettingValue<bool>("enable-high-rate-physics");

        auto updateStep = [&](float stepDelta) {
            if (inputDevMode) {
                auto& state = inputDebugStates[this];
                ++state.frame;
                state.delta = stepDelta;
                refreshInputDebugOverlay(state);
            } else {
                clearInputDebugState(this);
            }
            GJBaseGameLayer::update(stepDelta);
        };

#if defined(GEODE_IS_WINDOWS)
        highRatePhysicsEnabled = highRatePhysicsEnabled &&
            !mod->getSettingValue<bool>("enable-physics-bypass");
#endif

        if (!highRatePhysicsEnabled || dt <= 0.0f) {
            updateStep(dt);
            return;
        }

        int targetRate = mod->getSettingValue<int>("physics-rate");
        float scaledDelta = dt * targetRate;
        int substeps = static_cast<int>(std::ceil(scaledDelta - 0.01f));
        int maxSubsteps = targetRate / 30;
        if (substeps < 1) {
            substeps = 1;
        } else if (substeps > maxSubsteps) {
            substeps = maxSubsteps;
        }

        float substepDelta = dt / substeps;
        for (int step = 0; step < substeps; ++step) {
            updateStep(substepDelta);
        }
    }

    void handleButton(bool isPush, int button, bool isPlayer1) {
        if (Mod::get()->getSettingValue<bool>("input-dev-mode")) {
            recordInputDebugEvent(this, isPush, button, isPlayer1);
        }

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

    void onExit() {
        inputDebugStates.erase(this);
        GJBaseGameLayer::onExit();
    }
};
