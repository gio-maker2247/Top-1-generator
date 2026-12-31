#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/LevelTools.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/MusicDownloadManager.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

using namespace geode::prelude;

namespace {
constexpr int kBlock = 1;
constexpr int kSpike = 8;
constexpr float kFallbackBpm = 140.f;
constexpr float kFallbackDuration = 180.f;
constexpr float kMinBeatSpacing = 42.f;

enum class BeatKind : uint8_t { Rest, Floor, Ceiling, DoubleFloor, Platform, Split };

struct Plan {
    float bpm = kFallbackBpm;
    float duration = kFallbackDuration;
    float songOffset = 0.f;
    float startTime = 0.f;
    int totalBeats = 420;
    bool append = false;
};

float readSongDuration(LevelEditorLayer* editor) {
    if (!editor || !editor->m_levelSettings || !editor->m_levelSettings->m_level)
        return kFallbackDuration;

    auto level = editor->m_levelSettings->m_level;
    std::string path;
    int songID = level->m_songID;

    // Custom/Newgrounds songs use the path registered by Geometry Dash.
    // The built-in level soundtrack is exposed by GJGameLevel itself.
    if (songID > 0) {
        path = MusicDownloadManager::sharedState()->pathForSong(songID);
    } else {
        path = level->getAudioFileName();
    }

    if (path.empty()) return kFallbackDuration;

    auto audio = FMODAudioEngine::sharedEngine();
    if (!audio) return kFallbackDuration;

    // Geometry Dash's own song-trigger popup uses this same engine API to
    // obtain the selected track length. The result is milliseconds.
    audio->loadMusic(path);
    auto lengthMs = audio->getMusicLengthMS(0);
    if (lengthMs < 1000) return kFallbackDuration;
    return static_cast<float>(lengthMs) / 1000.f;
}

Plan makePlan(LevelEditorLayer* editor) {
    Plan p;
    if (!editor) return p;

    if (editor->m_levelSettings) {
        p.songOffset = editor->m_levelSettings->m_songOffset;
        if (editor->m_levelSettings->m_level) {
            int songID = editor->m_levelSettings->m_level->m_songID;
            if (songID > 0) {
                int bpm = LevelTools::getAudioBPM(songID);
                if (bpm > 0) p.bpm = static_cast<float>(bpm);
            }
            p.duration = readSongDuration(editor);
        }
    }

    // Existing levels are extended after their last placed object. Empty
    // levels are generated from the beginning of the song.
    if (editor->m_objects && editor->m_objects->count() > 0) {
        p.append = true;
        p.startTime = std::max(0.f, editor->timeForPos({editor->getLastObjectX(), 90.f}, 0, 0, false, 0));
    }

    // When extending an existing level, generate only the remaining song
    // section instead of adding another full track after the existing layout.
    if (p.append) p.duration = std::max(1.f, p.duration - p.startTime);
    p.totalBeats = std::clamp(
        static_cast<int>(std::ceil(p.duration * p.bpm / 60.f)), 1, 2400
    );
    return p;
}

cocos2d::CCPoint positionAt(LevelEditorLayer* editor, Plan const& p, float seconds) {
    // Use Geometry Dash's own editor time map so speed changes and song
    // offsets are respected rather than assuming a constant pixels/second.
    return editor->posForTime(std::max(0.f, seconds + p.songOffset));
}

void placeObject(LevelEditorLayer* editor, int id, float x, float y, float rotation = 0.f) {
    if (auto object = editor->createObject(id, {x, y}, false))
        object->setRotation(rotation);
}

void spikeRun(LevelEditorLayer* editor, float x, float y, int count, float gap, bool ceiling = false) {
    for (int i = 0; i < count; ++i)
        placeObject(editor, kSpike, x + gap * i, y, ceiling ? 180.f : 0.f);
}

BeatKind chooseBeat(int beat, float progress) {
    // A repeatable phrase grammar: every phrase has recovery beats, while
    // the later sections add tighter clusters and ceiling/floor alternation.
    static constexpr std::array<BeatKind, 16> phrase{{
        BeatKind::Floor, BeatKind::Rest, BeatKind::Ceiling, BeatKind::Floor,
        BeatKind::DoubleFloor, BeatKind::Rest, BeatKind::Split, BeatKind::Platform,
        BeatKind::Ceiling, BeatKind::Floor, BeatKind::Rest, BeatKind::Split,
        BeatKind::DoubleFloor, BeatKind::Ceiling, BeatKind::Platform, BeatKind::Floor
    }};
    auto kind = phrase[static_cast<size_t>(beat) % phrase.size()];
    if (progress > .35f && beat % 8 == 3) kind = BeatKind::Split;
    if (progress > .65f && beat % 8 == 5) kind = BeatKind::DoubleFloor;
    if (progress > .82f && beat % 4 == 2) kind = BeatKind::Ceiling;
    return kind;
}

void generateBeat(LevelEditorLayer* editor, Plan const& p, int beat) {
    float seconds = p.startTime + static_cast<float>(beat) * 60.f / p.bpm;
    auto here = positionAt(editor, p, seconds);
    auto next = positionAt(editor, p, seconds + 60.f / p.bpm);
    float beatWidth = next.x - here.x;

    // Guard against a missing/invalid time map. This fallback is only used
    // when the editor cannot calculate a valid horizontal position.
    if (!std::isfinite(here.x) || !std::isfinite(beatWidth) || beatWidth < 12.f || beatWidth > 1200.f) {
        here.x = 300.f + seconds * 250.f;
        beatWidth = 250.f * 60.f / p.bpm;
    }

    float progress = static_cast<float>(beat) / std::max(1, p.totalBeats);
    float gap = std::clamp(beatWidth * (progress > .7f ? .27f : .34f), kMinBeatSpacing, 92.f);
    float x = here.x + beatWidth * .12f;
    auto kind = chooseBeat(beat, progress);

    // Every beat uses a defined gameplay motif instead of scattering random
    // objects. The density ramps in sections and leaves recovery beats.
    switch (kind) {
        case BeatKind::Rest:
            if (progress > .8f && beat % 2 == 0)
                spikeRun(editor, x, 90.f, 1, gap);
            break;
        case BeatKind::Floor:
            spikeRun(editor, x, 90.f, progress > .72f ? 2 : 1, gap);
            break;
        case BeatKind::Ceiling:
            spikeRun(editor, x, 300.f, progress > .75f ? 2 : 1, gap, true);
            break;
        case BeatKind::DoubleFloor:
            spikeRun(editor, x, 90.f, 2 + (progress > .7f ? 1 : 0), gap);
            break;
        case BeatKind::Platform:
            placeObject(editor, kBlock, x + gap * .5f, (beat % 2) ? 165.f : 210.f);
            if (progress > .55f) spikeRun(editor, x + gap * 1.7f, 90.f, 1, gap);
            break;
        case BeatKind::Split:
            spikeRun(editor, x, 90.f, 1 + (progress > .75f ? 1 : 0), gap);
            spikeRun(editor, x + gap * 1.5f, 300.f, 1, gap, true);
            break;
    }
}

class GenerationLayer : public CCLayer {
    LevelEditorLayer* m_editor = nullptr;
    Plan m_plan;
    CCLabelBMFont* m_status = nullptr;
    CCSprite* m_fill = nullptr;
    int m_done = 0;
    bool m_finished = false;

    bool init(LevelEditorLayer* editor) {
        if (!CCLayer::init() || !editor) return false;
        m_editor = editor;
        m_plan = makePlan(editor);
        auto win = CCDirector::sharedDirector()->getWinSize();

        auto shade = CCLayerColor::create({0, 0, 0, 170});
        shade->setContentSize(win);
        addChild(shade);

        auto panel = CCScale9Sprite::create("GJ_square01.png");
        panel->setContentSize({310.f, 145.f});
        panel->setPosition({win.width / 2.f, win.height / 2.f});
        addChild(panel);

        auto title = CCLabelBMFont::create("TOP 1 GENERATOR", "goldFont.fnt");
        title->setScale(.65f);
        title->setPosition({win.width / 2.f, win.height / 2.f + 43.f});
        addChild(title);

        m_status = CCLabelBMFont::create("Preparing full-song layout...", "bigFont.fnt");
        m_status->setScale(.40f);
        m_status->setPosition({win.width / 2.f, win.height / 2.f + 12.f});
        addChild(m_status);

        auto bar = CCScale9Sprite::create("GJ_progressBar_001.png");
        bar->setContentSize({240.f, 12.f});
        bar->setPosition({win.width / 2.f, win.height / 2.f - 20.f});
        addChild(bar);

        m_fill = CCSprite::create("white square.png");
        if (m_fill) {
            m_fill->setColor({80, 220, 120});
            m_fill->setAnchorPoint({0.f, .5f});
            m_fill->setScaleY(.22f);
            m_fill->setScaleX(.01f);
            m_fill->setPosition({win.width / 2.f - 115.f, win.height / 2.f - 20.f});
            addChild(m_fill);
        }

        auto hint = CCLabelBMFont::create(
            m_plan.append ? "Extending the existing level" : "Generating a new full-song level",
            "chatFont.fnt");
        hint->setScale(.36f);
        hint->setPosition({win.width / 2.f, win.height / 2.f - 49.f});
        addChild(hint);
        scheduleUpdate();
        return true;
    }

    void update(float) override {
        if (m_finished || !m_editor) return;

        constexpr int kBeatsPerFrame = 4;
        for (int i = 0; i < kBeatsPerFrame && m_done < m_plan.totalBeats; ++i)
            generateBeat(m_editor, m_plan, m_done++);

        float progress = static_cast<float>(m_done) / m_plan.totalBeats;
        if (m_fill) m_fill->setScaleX(std::max(.01f, progress));
        if (m_status) {
            auto label = fmt::format("Generating layout... {}%", static_cast<int>(progress * 100.f));
            m_status->setString(label.c_str());
        }

        if (m_done >= m_plan.totalBeats) {
            m_finished = true;
            m_editor->updateOptions();
            if (m_status) m_status->setString("Top 1 generated!");
            unscheduleUpdate();
        }
    }

public:
    static GenerationLayer* create(LevelEditorLayer* editor) {
        auto ret = new GenerationLayer();
        if (ret && ret->init(editor)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(Top1EditorUI, EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;

        auto win = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("top1-generator-menu"_spr);
        menu->setPosition({0.f, 0.f});

        auto sprite = ButtonSprite::create("Create a Top 1", "goldFont.fnt", "GJ_button_01.png");
        sprite->setScale(.64f);
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(Top1EditorUI::onCreateTop1));
        button->setID("top1-generator-create-button"_spr);
        button->setPosition({win.width - 112.f, win.height - 62.f});
        menu->addChild(button);
        addChild(menu, 999);
        return true;
    }

    void onCreateTop1(CCObject*) {
        if (!m_editorLayer) {
            FLAlertLayer::create("Top 1 Generator", "The level editor is not available.", "OK")->show();
            return;
        }
        if (auto layer = GenerationLayer::create(m_editorLayer))
            m_editorLayer->addChild(layer, 10000);
    }
};
}
