#include <Geode/Geode.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include "PauseControls.hpp"
#include "DeferredGate.hpp"
#include "SchedulerAudit.hpp"
#include "AttemptEffects.hpp"
#include "NativeRetry.hpp"
#include "RuntimeCrash.hpp"
#include <Geode/fmod/fmod.hpp>
#include "Search.hpp"
#include "Replay.hpp"
#include "InputTrace.hpp"
#include "AudioSpeed.hpp"
#include "Verification.hpp"
#include "SearchPacing.hpp"
#include "InputHistory.hpp"
#include "SpeedControl.hpp"
#include "NativeSpeed.hpp"
#include <chrono>
#include <cmath>
#include <memory>
#include <limits>
#include <set>
#include <tuple>
#include <random>
#include <sstream>

using namespace geode::prelude;

namespace {
struct Session {
    PlayLayer* owner = nullptr;
    bool initialReset = true;
    gdbot::NativeRetry nativeRetry;
    gdbot::SchedulerAudit schedulerAudit;
    std::unique_ptr<gdbot::Search> search;
    std::vector<uint8_t> inputs;
    gdbot::Verification verification;
    gdbot::SearchPacing pacing;
    gdbot::SpeedControl speedControl;
    gdbot::InputHistory inputHistory;
    std::filesystem::path outputDirectory;
    std::filesystem::path differenceReport;
    gdbot::UniqueInputs uniqueInputs;
    std::string previousReplayName;
    std::string levelName;
    uint64_t exported = 0;
    uint64_t duplicatesSkipped = 0;
    uint64_t nextReplayNumber = 1;
    uint64_t attempt = 1;
    uint64_t maxAttempts = 0;
    uint8_t held = 0;
    bool active = false;
    bool resetting = false;
    bool injecting = false;
    bool pendingReset = false;
    bool failed = false;
    bool hitTickLimit = false;
    bool savedTestMode = false;
    bool restoreTestMode = false;
    bool completed = false;
    bool silicateExport = false;
    bool speedhackAudio = true;
    bool audioFailed = false;
    bool hideLevel = false;
    bool resyncHeld = false;
    bool historyTwoPlayers = false;
    std::array<uint8_t, 2> controlModes{};
    std::array<double, 2> nativeSpeeds{std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN()};
    std::set<std::tuple<unsigned, std::string, std::string>> speedTransitions;
} session;
gdbot::DeferredGate restartGate;
gdbot::RuntimeCrash runtimeCrash;
gdbot::AudioSpeed<FMOD::ChannelGroup> searchAudio;
Ref<CCLayerColor> hiddenScreen;
Ref<CCLabelBMFont> hiddenStatus;
Ref<CCLabelBMFont> hiddenHistoryCaption;
Ref<CCLabelBMFont> hiddenHistory;
Ref<Notification> progressNotice;

void clearProgressNotice() {
    if (!progressNotice) return;
    // Hide immediately, then cancel through Geode so its queue stays valid.
    progressNotice->setVisible(false);
    progressNotice->cancel();
    progressNotice = nullptr;
}

void showProgressNotice(std::string const& message) {
    clearProgressNotice();
    if (session.hideLevel) return;
    progressNotice = Notification::create(message, NotificationIcon::Info);
    progressNotice->show();
}

bool searchPaused() {
    return session.owner && (session.pacing.paused() || session.owner->m_isPaused);
}

void clearHiddenView() {
    hiddenStatus = nullptr;
    hiddenHistoryCaption = nullptr;
    hiddenHistory = nullptr;
    hiddenScreen = nullptr;
}

uint64_t randomSearchSeed() {
    auto seed = uint64_t(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    try {
        std::random_device entropy;
        seed ^= uint64_t(entropy()) << 32;
        seed ^= uint64_t(entropy());
    } catch (std::exception const& error) {
        log::warn("Random input seed uses the clock: {}", error.what());
    }
    return seed;
}

gdbot::InputMode diagnosticMode(PlayerObject* player) {
    if (!player) return gdbot::InputMode::Unknown;
    if (player->m_isDart) return gdbot::InputMode::Wave;
    if (player->m_isShip) return gdbot::InputMode::Ship;
    if (player->m_isRobot) return gdbot::InputMode::Robot;
    if (player->m_isBall) return gdbot::InputMode::Ball;
    if (player->m_isBird) return gdbot::InputMode::UFO;
    if (player->m_isSpider) return gdbot::InputMode::Spider;
    if (player->m_isSwing) return gdbot::InputMode::Swing;
    return gdbot::InputMode::Cube;
}

double forwardSearchPosition(PlayLayer* layer) {
    auto player = layer ? layer->m_player1 : nullptr;
    if (!player || player->m_isGoingLeft || player->m_isSideways)
        return std::numeric_limits<double>::quiet_NaN();
    return player->getPositionX();
}

void observeNativeSpeed(PlayerObject* player, unsigned index, size_t tick) {
    auto speed = player ? double(player->m_playerSpeed) : std::numeric_limits<double>::quiet_NaN();
    auto previous = session.nativeSpeeds[index];
    session.nativeSpeeds[index] = speed;
    if (!std::isfinite(speed) || !std::isfinite(previous) || std::abs(speed - previous) < 0.001) return;
    auto before = gdbot::nativeSpeedName(previous);
    auto after = gdbot::nativeSpeedName(speed);
    if (before == after) return;
    if (session.speedTransitions.size() < 32 && session.speedTransitions.emplace(index, before, after).second)
        log::info("Native P{} speed changed {} -> {} at input tick {}, level progress {:.2f}% (raw {} -> {})",
            index + 1, before, after, tick, session.owner->getCurrentPercent(), previous, speed);
}

void drawHiddenStatus() {
    auto size = CCDirector::sharedDirector()->getWinSize();
    if (!hiddenScreen) {
        hiddenScreen = CCLayerColor::create({0, 0, 0, 255}, size.width, size.height);
        hiddenStatus = CCLabelBMFont::create("", "bigFont.fnt");
        hiddenStatus->setAnchorPoint({0.5f, 1.f});
        hiddenStatus->setAlignment(kCCTextAlignmentCenter);
        hiddenScreen->addChild(hiddenStatus);
        hiddenHistoryCaption = CCLabelBMFont::create(
            "Last 30 ticks per trial | S=search V=verify | 0=released 1=held | -=inactive", "chatFont.fnt");
        hiddenHistoryCaption->setAnchorPoint({0.f, 1.f});
        hiddenHistoryCaption->setColor({160, 200, 255});
        hiddenScreen->addChild(hiddenHistoryCaption);
        hiddenHistory = CCLabelBMFont::create("", "chatFont.fnt");
        hiddenHistory->setAnchorPoint({0.f, 0.f});
        hiddenHistory->setAlignment(kCCTextAlignmentLeft);
        hiddenScreen->addChild(hiddenHistory);
    }
    hiddenScreen->setContentSize(size);
    auto width = std::max(1.f, size.width - 20.f);
    auto fit = [width](CCLabelBMFont* label, float preferred) {
        auto textWidth = label->getContentSize().width;
        label->setScale(textWidth > 0.f ? std::min(preferred, width / textWidth) : preferred);
    };
    hiddenStatus->setPosition({size.width / 2, size.height - 8.f});
    auto speed = session.pacing.maximum() ? std::string("Maximum") : fmt::format("{}x", session.pacing.speed());
    auto text = fmt::format("GD-Bot - {}\nBot rate: {} | Attempt: {} | Ticks: {} | Exports: {}\nGD speed: P1 {} | P2 {}\nSpeedhack: ON (locked) | Esc: pause",
        session.search->randomInputs() ? "Random inputs" : "Hidden search", speed, session.attempt,
        session.inputs.size(), session.exported, gdbot::nativeSpeedName(session.nativeSpeeds[0]),
        gdbot::nativeSpeedName(session.nativeSpeeds[1]));
    hiddenStatus->setString(text.c_str());
    fit(hiddenStatus, 0.3f);
    hiddenHistoryCaption->setPosition({10.f, size.height - 67.f});
    fit(hiddenHistoryCaption, 0.7f);
    // Keep the newest row at the bottom. As trials are appended, old rows
    // move up and leave the visible area; the retained history is bounded.
    auto rows = size_t(std::clamp(std::floor(std::max(0.f, size.height - 105.f) / (17.f * 0.7f)), 1.f, 30.f));
    auto history = session.inputHistory.describe(rows, session.historyTwoPlayers);
    hiddenHistory->setString(history.c_str());
    hiddenHistory->setPosition({10.f, 10.f});
    fit(hiddenHistory, 0.7f);
    hiddenScreen->visit();
}

void restoreSearchAudio() {
    if (!searchAudio.restore()) log::warn("Could not restore the previous audio pitch");
}

void syncSearchAudio(bool running) {
    if (!running || !session.speedControl.enabled() || !session.speedhackAudio || session.audioFailed || session.pacing.maximum()) {
        restoreSearchAudio();
        return;
    }
    auto engine = FMODAudioEngine::get();
    FMOD::ChannelGroup* master = nullptr;
    if (!engine || !engine->m_system ||
        engine->m_system->getMasterChannelGroup(&master) != FMOD_OK ||
        !searchAudio.apply(master, static_cast<float>(session.pacing.speed()))) {
        session.audioFailed = true;
        restoreSearchAudio();
        log::warn("Speedhack audio could not be enabled");
        Notification::create("GD-Bot: could not enable Speedhack audio", NotificationIcon::Info)->show();
    }
}

void applySpeedhackSetting(bool enabled) {
    if (!session.active || !session.owner || session.owner != PlayLayer::get()) return;
    if (session.speedControl.locked() && !enabled) {
        // Hidden mode owns the effective state, including changes from settings.
        Mod::get()->setSettingValue<bool>("speedhack", true);
        return;
    }
    if (!session.speedControl.setEnabled(enabled)) return;
    session.pacing.setSpeed(session.speedControl.effectiveSpeed());
    syncSearchAudio(!session.resetting && !searchPaused());
    auto speed = session.pacing.maximum() ? std::string("maximum") : fmt::format("{}x", session.pacing.speed());
    log::info("Speedhack {}: effective speed {}, search preserved", enabled ? "ON" : "OFF", speed);
    showProgressNotice(fmt::format("GD-Bot: Speedhack {} ({})", enabled ? "ON" : "OFF", speed));
}

void releaseButtons() {
    if (!session.owner) return;
    session.injecting = true;
    session.owner->handleButton(false, 1, true);
    session.owner->handleButton(false, 1, false);
    session.injecting = false;
    session.held = 0;
}

void cancelDelayedRestart() {
    if (!session.owner) return;
    auto resetSelector = static_cast<void (CCObject::*)()>(&PlayLayer::delayedResetLevel);
    session.owner->unschedule(reinterpret_cast<cocos2d::SEL_SCHEDULE>(resetSelector));
}

void restartAttempt() {
    if (!session.owner || session.nativeRetry.waiting()) return;
    session.pendingReset = true;
    cancelDelayedRestart();
    auto ticket = restartGate.request();
    if (!ticket) return;
    Ref<PlayLayer> owner = session.owner;
    geode::queueInMainThread([owner, ticket = *ticket] {
        if (!restartGate.take(ticket) || session.owner != owner.data() || !session.pendingReset) return;
        if (searchPaused()) return; // Resume will request the still-pending reset.
        if (CCScheduler::get()->m_bUpdateHashLocked) { restartAttempt(); return; }
        if (session.attempt <= 3) log::info("Deferred reset outside scheduler traversal: attempt {}", session.attempt);
        cancelDelayedRestart();
        bool previous = session.resetting;
        session.resetting = true;
        bool initial = session.initialReset;
        session.initialReset = false;
        session.schedulerAudit.inspect("before restart");
        if (initial) owner->fullReset();
        else owner->resetLevel(); // Match the native normal-mode death retry.
        if (session.owner == owner.data()) {
            session.schedulerAudit.inspect("after restart");
            session.resetting = previous;
        }
    });
}

void stop(std::string const& message, bool resetAttempt = true) {
    runtimeCrash.disarm();
    bool nativeDeath = session.nativeRetry.waiting();
    session.nativeRetry.reset();
    restartGate.cancel();
    session.active = false;
    clearProgressNotice();
    clearHiddenView();
    restoreSearchAudio();
    releaseButtons();
    session.pendingReset = resetAttempt;
    session.failed = false;
    session.hitTickLimit = false;
    session.completed = false;
    session.verification.clear();
    if (!resetAttempt && !nativeDeath) cancelDelayedRestart();
    log::info("GD-Bot: {}", message);
    Notification::create(fmt::format("{} ({} exported)", message, session.exported), NotificationIcon::Info, 6.f)->show();
}
}

class $modify(BotCommands, GJBaseGameLayer) {
    void visit() {
        if (session.active && static_cast<GJBaseGameLayer*>(this) == session.owner &&
            session.hideLevel && !searchPaused()) {
            drawHiddenStatus();
            return;
        }
        GJBaseGameLayer::visit();
    }

    void update(float dt) {
        auto searching = [this] {
            return session.active && static_cast<GJBaseGameLayer*>(this) == session.owner
                && !session.resetting && !session.pendingReset && !searchPaused();
        };
        bool ours = static_cast<GJBaseGameLayer*>(this) == session.owner;
        if (ours && session.active && session.nativeRetry.waiting() && !session.resetting) {
            session.schedulerAudit.stage("waiting for native death reset");
            restoreSearchAudio();
            if (searchPaused()) return;
            GJBaseGameLayer::update(dt); // Let the native death action finish normally.
            if (session.owner == static_cast<GJBaseGameLayer*>(this) && session.active && session.nativeRetry.tick(dt))
                stop("GD-Bot: native retry did not arrive; restart the level manually", false);
            return;
        }
        if (ours && session.pendingReset && !session.resetting && !searchPaused()) {
            restartAttempt();
            return;
        }
        if (!ours || !session.active || session.resetting) {
            GJBaseGameLayer::update(dt);
            return;
        }
        if (searchPaused()) {
            restoreSearchAudio();
            return;
        }
        if (!session.pacing.beginFrame(dt)) {
            restoreSearchAudio();
            return;
        }
        if (!searching()) return;
        syncSearchAudio(true);
        // Bound individual batches and yield to input/rendering regularly,
        // including in maximum-speed mode. Physics still uses native 240 TPS.
        auto stepDt = std::min(dt, 1.f / 30.f);
        auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(20);
        while (searching() && session.pacing.takeUpdate(stepDt)) {
            GJBaseGameLayer::update(stepDt);
            // checkForEnd can run after the final processCommands in a batch.
            // Give that update a chance to report the finish before timing out.
            if (session.owner == static_cast<GJBaseGameLayer*>(this) && session.active && !searchPaused() && !session.resetting &&
                !session.pendingReset && session.verification.replaying() && !session.inputs.empty() &&
                session.inputs.size() >= session.verification.solution().size()) {
                log::warn("Verification update ended without reaching the finish: expected {} input ticks, replayed {}, progress {}",
                    session.verification.solution().size(), session.inputs.size(), m_gameState.m_currentProgress);
                stop("GD-Bot: solution could not be reproduced");
            }
            // The entire scheduler traversal must finish before a reset can
            // remove/recreate nodes that other mods also schedule.
            if (session.owner == static_cast<GJBaseGameLayer*>(this) && !searchPaused() && !session.resetting && session.pendingReset) {
                restartAttempt();
                break;
            }
            if (std::chrono::steady_clock::now() >= deadline) break;
        }
        if (ours) syncSearchAudio(searching());
    }

    void handleButton(bool down, int button, bool player1) {
        if (session.active && static_cast<GJBaseGameLayer*>(this) == session.owner && !session.injecting) return;
        GJBaseGameLayer::handleButton(down, button, player1);
    }

    void processCommands(float dt, bool halfTick, bool lastTick) {
        if (session.active && static_cast<GJBaseGameLayer*>(this) == session.owner && searchPaused()) return;
        if (session.active && static_cast<GJBaseGameLayer*>(this) == session.owner && !session.resetting && !session.pendingReset && !session.failed) {
            // Fixed TPS is part of the exported replay contract. Reject other
            // timing instead of silently writing a replay with incorrect frames.
            if (halfTick || !std::isfinite(dt) || std::abs(dt - 1.f / 240.f) > 0.00001f) {
                stop("GD-Bot: requires 240 TPS without half ticks");
            } else if (!session.verification.replaying() && session.search->atLimit()) {
                session.search->observeProgress(forwardSearchPosition(session.owner));
                session.failed = true;
                session.hitTickLimit = true;
                session.pendingReset = true;
            } else {
                bool independentP2 = session.historyTwoPlayers && m_gameState.m_isDualMode && m_player2;
                uint8_t availablePlayers = independentP2 ? 3 : 1;
                observeNativeSpeed(m_player1, 0, session.inputs.size());
                observeNativeSpeed(independentP2 ? m_player2 : nullptr, 1, session.inputs.size());
                uint8_t mask;
                if (session.verification.replaying()) {
                    auto const& candidate = session.verification.solution();
                    // Keep the last button state for any remaining ticks in
                    // this frame; record them so final cleanup is exported at
                    // the actual verified finish rather than too early.
                    mask = session.inputs.size() < candidate.size() ? candidate[session.inputs.size()] :
                        (candidate.empty() ? 0 : candidate.back());
                } else {
                    uint8_t holdPlayers = 0;
                    uint8_t robotPlayers = 0;
                    uint8_t groundedPlayers = 0;
                    uint8_t modeChanges = 0;
                    for (unsigned p = 0; p < 2; ++p) {
                        auto player = p == 0 ? m_player1 : independentP2 ? m_player2 : nullptr;
                        uint8_t mode = !player ? 0 : player->m_isDart ? 1 :
                            player->m_isShip ? 2 : player->m_isRobot ? 3 : 0;
                        if (mode == 1 || mode == 2) holdPlayers |= 1u << p;
                        if (mode == 3) robotPlayers |= 1u << p;
                        if (player && player->m_isOnGround) groundedPlayers |= 1u << p;
                        if (mode != session.controlModes[p]) modeChanges |= 1u << p;
                        session.controlModes[p] = mode;
                    }
                    mask = session.search->next(holdPlayers, modeChanges, robotPlayers, groundedPlayers, availablePlayers);
                }
                if (mask & ~availablePlayers) {
                    stop("GD-Bot: player availability changed during verification");
                    GJBaseGameLayer::processCommands(dt, halfTick, lastTick);
                    return;
                }
                session.inputs.push_back(mask);
                session.injecting = true;
                for (unsigned p = 0; p < 2; ++p) {
                    unsigned bit = 1u << p;
                    if (!(availablePlayers & bit)) {
                        if (session.held & bit) GJBaseGameLayer::handleButton(false, 1, p == 0);
                        continue;
                    }
                    bool needsSync = false;
                    if (session.resyncHeld) {
                        auto player = p == 0 ? m_player1 : m_player2;
                        if (player) {
                            auto holding = player->m_holdingButtons.find(1);
                            bool actual = holding != player->m_holdingButtons.end() && holding->second;
                            needsSync = actual != ((mask & bit) != 0);
                        }
                    }
                    if (needsSync || (session.held & bit) != (mask & bit))
                        GJBaseGameLayer::handleButton((mask & bit) != 0, 1, p == 0);
                }
                session.injecting = false;
                session.held = mask;
                session.resyncHeld = false;
                if (session.hideLevel)
                    session.inputHistory.record(session.attempt, session.verification.replaying(),
                        session.inputs.size() - 1, mask, diagnosticMode(m_player1), diagnosticMode(independentP2 ? m_player2 : nullptr),
                        session.nativeSpeeds[0], session.nativeSpeeds[1]);
            }
        }
        GJBaseGameLayer::processCommands(dt, halfTick, lastTick);
    }
};

class $modify(BotPlayLayer, PlayLayer) {
    void pauseGame(bool unfocused) {
        bool ours = session.owner == this && session.active;
        if (ours) {
            session.pacing.pause();
            restoreSearchAudio();
            if (!session.nativeRetry.waiting()) cancelDelayedRestart();
        }
        PlayLayer::pauseGame(unfocused);
        if (ours && !m_isPaused && session.active) session.pacing.resume();
    }

    void resume() {
        bool resumeSearch = session.owner == this && session.active && searchPaused();
        if (resumeSearch) session.pacing.pause();
        PlayLayer::resume();
        if (resumeSearch && session.active) {
            session.pacing.resume();
            session.resyncHeld = true;
        }
    }

    void resetLevel() {
        bool ours = session.owner == this;
        bool nativeDeath = ours && session.nativeRetry.waiting();
        if (ours && session.active && nativeDeath) session.schedulerAudit.inspect("before native death reset");
        if (ours) {
            restartGate.cancel();
            if (nativeDeath) session.nativeRetry.takeResult();
            session.nativeRetry.reset();
            session.pacing.setSpeed(session.pacing.speed());
        }
        if (ours && session.active && (session.failed || session.completed)) {
            bool more = session.completed ? session.search->advance(session.verification.solution().size()) :
                (session.hitTickLimit ? session.search->advanceAtLimit() : session.search->advance());
            if (!more) {
                stop("GD-Bot: Done!");
                auto scope = session.search->deathBacktracking()
                    ? "Death-backtracking candidates exhausted. This does not prove all solutions were explored. "
                    : session.search->automaticEnd()
                    ? "All reachable input branches have been checked. "
                    : "All input sequences within the configured tick limit have been checked. ";
                auto message = fmt::format(
                    "{}"
                    "{} unique replay(s) exported. {} duplicate(s) skipped.", scope, session.exported, session.duplicatesSkipped);
                if (session.exported != 0)
                    message += " Input differences are in GD-Bot's save folder (reports).";
                if (session.silicateExport)
                    message += " Open Silicate's replay menu to load them.";
                FLAlertLayer::create("GD-Bot: Done!", message, "OK")->show();
            } else if (session.maxAttempts != 0 && session.attempt >= session.maxAttempts) {
                stop("GD-Bot: attempt limit reached; search incomplete");
            } else {
                ++session.attempt;
                session.verification.clear();
            }
        }
        if (ours) {
            releaseButtons();
            session.pendingReset = false;
            session.failed = false;
            session.hitTickLimit = false;
            session.completed = false;
            session.inputs.clear();
            session.resyncHeld = false;
            session.controlModes = {};
            session.nativeSpeeds.fill(std::numeric_limits<double>::quiet_NaN());
            if (session.active) {
                session.search->replay();
                session.verification.onReset();
            }
        }
        if (ours && session.active) {
            // Reset may simulate an initial tick. Seed that tick as well as
            // the later scheduled ticks, using the replay's metadata seed.
            m_randomSeed = 0;
            m_replayRandSeed = 0;
            m_recordSeed = 0;
        }
        bool previousResetting = session.resetting;
        if (ours) session.resetting = true;
        if (ours && !nativeDeath && (session.active || session.restoreTestMode)) {
            auto count = gdbot::retireAttemptCircles(this);
            if (count && session.attempt <= 3)
                log::info("Retired {} circle effects before reset (actions, timers and delegates cleared)", count);
        }
        PlayLayer::resetLevel();
        if (ours && session.active && nativeDeath) session.schedulerAudit.inspect("after native death reset");
        if (ours) session.resetting = previousResetting;
        if (ours && session.active) {
            m_isTestMode = true;
            // Match the SLC metadata seed on every replayed prefix.
            m_randomSeed = 0;
            m_replayRandSeed = 0;
            m_recordSeed = 0;
        }
        if (ours && session.restoreTestMode && !session.active) {
            m_isTestMode = session.savedTestMode;
            session.restoreTestMode = false;
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        auto position = session.owner == this && session.active ? forwardSearchPosition(this)
            : std::numeric_limits<double>::quiet_NaN();
        PlayLayer::destroyPlayer(player, object);
        if (session.owner == this && session.active && !searchPaused() && !session.pendingReset && player->m_isDead) {
            session.nativeRetry.beginDeath();
            if (session.verification.replaying()) {
                stop("GD-Bot: solution died during verification", false);
                return;
            }
            session.search->observeProgress(position);
            session.failed = true;
            session.pendingReset = true;
        }
    }

    void playEndAnimationToPos(CCPoint position) {
        if (session.owner == this && session.active) {
            handleBotFinish();
            return;
        }
        PlayLayer::playEndAnimationToPos(position);
    }

    void levelComplete() {
        // Completion animations/callbacks never verify a candidate. Only an
        // actual finish signal from the current attempt can do that.
        if (session.owner == this && session.active) return;
        PlayLayer::levelComplete();
    }

    void handleBotFinish() {
        if (session.owner != this || !session.active) return;
        if (searchPaused()) return;
        if (session.failed || session.pendingReset) return;
        if (!session.verification.replaying()) {
            if (session.uniqueInputs.contains(gdbot::inputTrace(session.inputs))) {
                session.verification.skipCandidate(session.inputs);
                ++session.duplicatesSkipped;
                session.completed = true;
                session.pendingReset = true;
                log::info("Skipping duplicate input sequence ({} skipped)", session.duplicatesSkipped);
                return;
            }
        }
        auto result = session.verification.finish(session.inputs);
        if (result == gdbot::FinishResult::NeedsReplay) {
            log::info("Finish captured before animation: attempt {}, input ticks {}, progress {}. Starting verification after reset.",
                session.attempt, session.inputs.size(), m_gameState.m_currentProgress);
            session.pendingReset = true;
            showProgressNotice("GD-Bot: verifying solution...");
            return;
        }
        if (result == gdbot::FinishResult::Ignored) return;
        if (result == gdbot::FinishResult::Mismatch) {
            log::warn("Verification finish mismatch: expected {} input ticks, got {}",
                session.verification.solution().size(), session.inputs.size());
            stop("GD-Bot: completion changed during verification");
            return;
        }
        log::info("Verification reached the finish: {} replayed ticks, {} candidate ticks, matching input events",
            session.inputs.size(), session.verification.solution().size());
        clearProgressNotice();
        try {
            auto trace = gdbot::inputTrace(session.inputs);
            std::ostringstream difference;
            auto path = gdbot::saveNextReplay(session.outputDirectory, session.levelName,
                session.nextReplayNumber, session.inputs);
            auto filenameBytes = path.filename().u8string();
            std::string filename(filenameBytes.begin(), filenameBytes.end());
            gdbot::describeDifference(difference, filename, trace,
                session.previousReplayName, session.uniqueInputs.previous());
            ++session.exported;
            session.uniqueInputs.remember(std::move(trace));
            session.previousReplayName = filename;
            log::info("SLC replay saved to {}", path.string());
            log::info("{}", difference.str());
            try {
                std::filesystem::create_directories(session.differenceReport.parent_path());
                std::ofstream report;
                report.exceptions(std::ios::failbit | std::ios::badbit);
                report.open(session.differenceReport, std::ios::app | std::ios::binary);
                report << difference.str();
                report.close();
            } catch (std::exception const& error) {
                log::error("Could not write difference report: {}", error.what());
                stop("GD-Bot: report failed; exported replay was kept");
                return;
            }
            showProgressNotice(fmt::format("GD-Bot: {} unique exports, searching for more...", session.exported));
            session.completed = true;
            session.pendingReset = true;
        } catch (std::exception const& error) {
            log::error("Could not export SLC: {}", error.what());
            stop("GD-Bot: export failed; check the log");
        }
        // Keep this attempt in test mode until reset; don't submit completion.
    }

    void onQuit() {
        if (session.owner == this) {
            runtimeCrash.disarm();
            if (session.active || session.restoreTestMode) gdbot::retireAttemptCircles(this);
            clearProgressNotice();
            clearHiddenView();
            restoreSearchAudio();
            session.active = false;
            releaseButtons();
            restartGate.cancel();
            session = Session{};
        }
        PlayLayer::onQuit();
    }

    void onExit() {
        if (session.owner == this) {
            runtimeCrash.disarm();
            if (session.active || session.restoreTestMode) gdbot::retireAttemptCircles(this);
            clearProgressNotice();
            clearHiddenView();
            restoreSearchAudio();
            restartGate.cancel();
            session = Session{};
        }
        PlayLayer::onExit();
    }
};

class $modify(BotPauseLayer, PauseLayer) {
    void customSetup() {
        if (session.owner == PlayLayer::get() && session.active) session.pacing.pause();
        restoreSearchAudio();
        PauseLayer::customSetup();
        addBotControls();
    }

    void addBotControls() {
        gdbot::addPauseLauncher(this, "fp.gd-bot/controls", "GD-Bot", this,
            menu_selector(BotPauseLayer::onOpenControls), 0);
    }

    void onOpenControls(CCObject*) {
        auto popup = gdbot::PauseControls::create(this, "GD-Bot",
            session.active ? "Search is running" : "Search is stopped", {
                {"Start GD-Bot", !session.active, [this] { onStartBot(nullptr); }},
                {"Stop GD-Bot", session.active, [this] { onStopBot(nullptr); }},
                {"Settings", true, [this] { onBotSettings(nullptr); }}
            });
        if (popup) popup->show();
    }

    void onBotSettings(CCObject*) {
        geode::openSettingsPopup(Mod::get());
    }

    void onStopBot(CCObject*) {
        if (session.owner == PlayLayer::get() && session.active)
            stop("GD-Bot stopped", false);
        // Stay paused. The Stop control always keeps its Stop callback, even
        // if it receives another click after the session became inactive.
        addBotControls();
    }

    void onStartBot(CCObject*) {
        if (session.active) return;
        auto play = PlayLayer::get();
        if (!play) return;
        if (play->m_player1 && play->m_player1->m_isDead) {
            FLAlertLayer::create("GD-Bot", "Resume and let the current death animation finish, then pause and start the bot. This avoids a competing reset.", "OK")->show();
            return;
        }
        auto speed = Mod::get()->getSettingValue<double>("search-speed");
        if (!std::isfinite(speed) || speed < 0.0) {
            FLAlertLayer::create("GD-Bot", "Search speed must be finite and non-negative. Use 0 for maximum speed.", "OK")->show();
            return;
        }
        if (play->m_isPlatformer || play->m_isPracticeMode || play->m_startPosObject) {
            FLAlertLayer::create("GD-Bot", "Use a classic level in normal mode without a Start Pos.", "OK")->show();
            return;
        }
        bool originalTestMode = session.owner == play && session.restoreTestMode
            ? session.savedTestMode : play->m_isTestMode;
        restoreSearchAudio();
        clearProgressNotice();
        clearHiddenView();
        runtimeCrash.disarm();
        restartGate.cancel();
        session = Session{};
        session.owner = play;
        session.hideLevel = Mod::get()->getSettingValue<bool>("hide-level");
        session.speedControl.configure(speed, Mod::get()->getSettingValue<bool>("speedhack"), session.hideLevel);
        session.pacing.setSpeed(session.speedControl.effectiveSpeed());
        if (session.hideLevel && !Mod::get()->getSettingValue<bool>("speedhack"))
            Mod::get()->setSettingValue<bool>("speedhack", true);
        bool requestedP2 = Mod::get()->getSettingValue<bool>("two-players");
        bool levelHasIndependentP2 = play->m_levelSettings
            ? play->m_levelSettings->m_twoPlayerMode : play->m_level->m_twoPlayerMode;
        session.historyTwoPlayers = requestedP2 && levelHasIndependentP2;
        session.levelName = play->m_level->m_levelName;
        session.savedTestMode = originalTestMode;
        session.speedhackAudio = Mod::get()->getSettingValue<bool>("speedhack-audio");
        session.restoreTestMode = true;
        bool randomInputs = Mod::get()->getSettingValue<bool>("random-inputs");
        auto inputSeed = randomInputs ? randomSearchSeed() : uint64_t(0);
        session.search = std::make_unique<gdbot::Search>(
            Mod::get()->getSettingValue<int64_t>("max-ticks"),
            session.historyTwoPlayers,
            Mod::get()->getSettingValue<bool>("death-backtracking"),
            Mod::get()->getSettingValue<bool>("continuous-backtracking"), randomInputs, inputSeed);
        session.maxAttempts = Mod::get()->getSettingValue<int64_t>("max-attempts");
        auto stamp = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        session.outputDirectory = std::filesystem::path(Mod::get()->getSaveDir().string()) /
            "replays" / fmt::format("level-{}-{}", play->m_level->m_levelID.value(), stamp);
        session.differenceReport = std::filesystem::path(Mod::get()->getSaveDir().string()) /
            "reports" / fmt::format("level-{}-{}-differences.txt", play->m_level->m_levelID.value(), stamp);
        if (Mod::get()->getSettingValue<bool>("silicate-export")) {
            if (auto silicate = Loader::get()->getLoadedMod("peony.silicate")) {
                // Use Geode's public mod directory API; Silicate 1.1.5 stores
                // its replay library directly in persistent/replays.
                session.outputDirectory = std::filesystem::path(silicate->getPersistentDir().string()) / "replays";
                session.silicateExport = true;
            } else {
                Notification::create("Silicate not loaded: using GD-Bot's replay folder", NotificationIcon::Info)->show();
            }
        }
        log::info("Replay export directory: {}", session.outputDirectory.string());
        log::info("Input difference report: {}", session.differenceReport.string());
        log::info("Search strategy: {}", session.search->randomInputs() ? "random inputs" :
            session.search->deathBacktracking() ? "death backtracking" : "exhaustive");
        if (randomInputs) log::info("Random input seed: {} (gameplay/replay seed remains 0)", inputSeed);
        log::info("Independent P2 requested: {}; level supports it: {}; enabled only during dual sections: {}",
            requestedP2, levelHasIndependentP2, session.historyTwoPlayers);
        log::info("Continuous Wave/Ship backtracking: {}", session.search->continuousBacktracking());
        log::info("Speedhack: {}; configured speed: {}; effective speed: {}; hidden lock: {}",
            session.speedControl.enabled(), speed, session.pacing.speed(), session.speedControl.locked());
        if (!runtimeCrash.arm(&session.schedulerAudit, std::filesystem::path(Mod::get()->getSaveDir().string()) / "diagnostics"))
            log::warn("Runtime crash diagnostic file could not be opened");
        session.active = true;
        session.pendingReset = true;
        play->m_isTestMode = true;
        // All attempts must reset under the same unpaused conditions, including
        // the first search started from the pause menu.
        onResume(nullptr);
        restartAttempt();
        showProgressNotice(session.search->randomInputs() ? "GD-Bot: searching with random inputs..." : session.search->automaticEnd()
            ? "GD-Bot: searching until the finish is detected..."
            : "GD-Bot: searching...");
    }
};

$on_game(Loaded) {
    listenForSettingChanges<bool>("speedhack", [](bool enabled) {
        applySpeedhackSetting(enabled);
    });
    listenForKeybindSettingPresses("toggle-speedhack", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat || !session.active || !session.owner || session.owner != PlayLayer::get()) return;
        if (session.speedControl.locked()) return;
        Mod::get()->setSettingValue<bool>("speedhack", !session.speedControl.enabled());
    });
}
