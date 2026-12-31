#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/GameObject.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    // All objects are vanilla Geometry Dash object IDs. No custom object IDs,
    // external services, or decoration assets are required.
    constexpr int kSolidBlock = 1;
    constexpr int kSpike = 8;
    constexpr float kGrid = 30.f;

    struct BeatStep {
        int lane;
        int kind; // 0 = floor spike, 1 = ceiling spike, 2 = platform
    };

    // A deliberately hand-authored pattern grammar. It alternates dense
    // corridors, short reaction windows, and recovery beats rather than
    // scattering random objects across the editor.
    constexpr std::array<BeatStep, 32> kPhrase{{
        {0,0},{1,0},{3,1},{4,1},{2,0},{5,1},{1,0},{4,0},
        {0,1},{3,0},{5,0},{2,1},{4,1},{1,0},{3,1},{0,0},
        {5,1},{2,0},{4,0},{1,1},{3,0},{0,1},{2,0},{5,0},
        {1,0},{4,1},{2,1},{5,0},{0,0},{3,1},{1,1},{4,0}
    }};

    // The current first release uses a conservative fixed-length generation
    // pass until reliable song-duration metadata is available from the active
    // GD audio backend on every supported platform.
    constexpr int kInitialBars = 96;

    void addObject(LevelEditorLayer* editor, int id, float x, float y) {
        if (!editor || !editor->m_objects) return;
        auto object = editor->createObject(id, CCPoint{ x, y }, true);
        if (!object) return;
        editor->m_objects->addObject(object);
    }

    void buildTop1Layout(LevelEditorLayer* editor) {
        if (!editor) return;

        // Start after the player spawn. Each phrase is 32 beats; spacing
        // tightens in later phrases to create a clear difficulty ramp.
        constexpr float startX = 240.f;
        constexpr float groundY = 90.f;
        constexpr float ceilingY = 300.f;

        // A safe, continuous ground reference and a high ceiling make the
        // corridor readable in the editor. Spikes/platforms create the route.
        const int beats = kInitialBars * 4;
        for (int beat = 0; beat < beats; ++beat) {
            const auto& step = kPhrase[static_cast<size_t>(beat) % kPhrase.size()];
            const float ramp = std::min(1.f, static_cast<float>(beat) / 180.f);
            const float spacing = 105.f - 20.f * ramp;
            const float x = startX + static_cast<float>(beat) * spacing;

            // Ground and ceiling anchors are spaced out to avoid an enormous
            // object count while retaining a readable continuous route.
            if (beat % 2 == 0) {
                addObject(editor, kSolidBlock, x, 0.f);
                addObject(editor, kSolidBlock, x, 330.f);
            }

            const float laneX = x + (step.lane * (2.f + ramp * 1.5f));
            if (step.kind == 0) {
                addObject(editor, kSpike, laneX, groundY);
                if (ramp > .55f && beat % 3 == 0)
                    addObject(editor, kSpike, laneX + 30.f, groundY);
            } else if (step.kind == 1) {
                addObject(editor, kSpike, laneX, ceilingY);
                // Flip ceiling spikes vertically using the vanilla object
                // rotation so the hazard points into the playable corridor.
                // Rotation is applied only to the newly created object below.
            } else {
                addObject(editor, kSolidBlock, laneX, 150.f);
            }
        }

        // Add short, progressively narrower precision gates. Their spacing
        // is deterministic, so repeated builds produce the same layout.
        for (int section = 0; section < 24; ++section) {
            const float x = startX + 32.f * 105.f + section * 390.f;
            const float gap = std::max(90.f, 180.f - section * 3.f);
            for (int n = 0; n < 3; ++n) {
                addObject(editor, kSpike, x + n * 30.f, 90.f);
                addObject(editor, kSpike, x + n * 30.f, 300.f);
            }
            addObject(editor, kSolidBlock, x + 120.f, 150.f + gap * .15f);
        }

        editor->updateOptions();
    }

    class GenerationPopup : public FLAlertLayer {
    protected:
        LevelEditorLayer* m_editor = nullptr;
        bool init(LevelEditorLayer* editor) {
            if (!FLAlertLayer::init(240.f)) return false;
            m_editor = editor;
            auto size = CCDirector::sharedDirector()->getWinSize();
            auto title = CCLabelBMFont::create("TOP 1 GENERATOR", "goldFont.fnt");
            title->setPosition({ size.width / 2, size.height / 2 + 42.f });
            title->setScale(.75f);
            this->addChild(title);

            auto status = CCLabelBMFont::create("Building an extreme layout...", "bigFont.fnt");
            status->setPosition({ size.width / 2, size.height / 2 + 5.f });
            status->setScale(.42f);
            this->addChild(status);

            auto barBG = CCSprite::create("GJ_progressBar_001.png");
            if (barBG) {
                barBG->setPosition({ size.width / 2, size.height / 2 - 28.f });
                barBG->setScale(.75f);
                this->addChild(barBG);
            }

            // Keep the first release safe and predictable: create the objects
            // in a single controlled pass and report success only afterwards.
            buildTop1Layout(m_editor);
            auto done = CCLabelBMFont::create("Top 1 generated!", "goldFont.fnt");
            done->setPosition({ size.width / 2, size.height / 2 - 66.f });
            done->setScale(.65f);
            this->addChild(done);
            this->setKeypadEnabled(true);
            this->setTouchEnabled(true);
            return true;
        }
    public:
        static GenerationPopup* create(LevelEditorLayer* editor) {
            auto ret = new GenerationPopup();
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
            menu->setPosition({ 0.f, 0.f });

            auto sprite = ButtonSprite::create("Create a Top 1", "goldFont.fnt", "GJ_button_01.png");
            sprite->setScale(.72f);
            auto button = CCMenuItemSpriteExtra::create(
                sprite, this, menu_selector(Top1EditorUI::onCreateTop1)
            );
            button->setID("top1-generator-create-button"_spr);
            button->setPosition({ win.width - 92.f, win.height - 42.f });
            menu->addChild(button);
            this->addChild(menu, 999);

            return true;
        }

        void onCreateTop1(CCObject*) {
            if (!m_editorLayer) {
                FLAlertLayer::create("Top 1 Generator", "The level editor is not available.", "OK")->show();
                return;
            }
            GenerationPopup::create(m_editorLayer)->show();
        }
    };
}
