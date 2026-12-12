#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <vector>

using namespace geode::prelude;

struct ClickEvent {
    float timestamp;
    bool isDown;
    int button;
};

struct GdRecState {
    bool isRecording = false;
    bool isPlaying = false;
    int lastAttempts = 0;
    std::vector<ClickEvent> clicks;
} g_gdrec;

void setOverlayVisible(CCNode* overlay, bool visible) {
    if (!overlay) return;
    bool hideOnCapture = Mod::get()->getSettingValue<bool>("hide-button-on-capture");
    if (!visible && !hideOnCapture) return;
    overlay->setVisible(visible);
}

void captureFrameWithoutOverlay(CCNode* overlay) {
    setOverlayVisible(overlay, false);

    // TODO: захват кадра буфера сцены (OpenGL / render pipeline)

    setOverlayVisible(overlay, true);
}

class GdRecPopup : public geode::Popup {
protected:
    CCLabelBMFont* m_statusLabel = nullptr;
    CCLabelBMFont* m_statsLabel = nullptr;

    bool init() override {
        if (!Popup::init(310.f, 205.f)) return false;

        this->setTitle("GdRec Menu");
        auto winSize = m_mainLayer->getContentSize();

        m_statusLabel = CCLabelBMFont::create(
            g_gdrec.isRecording ? "Status: RECORDING" : "Status: IDLE",
            "bigFont.fnt"
        );
        m_statusLabel->setScale(0.55f);
        m_statusLabel->setPosition({ winSize.width / 2.f, winSize.height - 55.f });
        if (g_gdrec.isRecording) {
            m_statusLabel->setColor({ 255, 80, 80 });
        }
        m_mainLayer->addChild(m_statusLabel);

        auto statsText = fmt::format(
            "Clicks: {} | Attempts: {}",
            g_gdrec.clicks.size(),
            g_gdrec.lastAttempts
        );
        m_statsLabel = CCLabelBMFont::create(statsText.c_str(), "chatFont.fnt");
        m_statsLabel->setScale(0.85f);
        m_statsLabel->setPosition({ winSize.width / 2.f, winSize.height - 88.f });
        m_mainLayer->addChild(m_statsLabel);

        auto recSpr = ButtonSprite::create(
            g_gdrec.isRecording ? "Stop" : "Record",
            "goldFont.fnt",
            "GJ_button_01.png",
            0.8f
        );
        auto recBtn = CCMenuItemSpriteExtra::create(
            recSpr,
            this,
            menu_selector(GdRecPopup::onToggleRecord)
        );

        auto clearSpr = ButtonSprite::create(
            "Clear",
            "goldFont.fnt",
            "GJ_button_06.png",
            0.8f
        );
        auto clearBtn = CCMenuItemSpriteExtra::create(
            clearSpr,
            this,
            menu_selector(GdRecPopup::onClear)
        );

        auto menu = CCMenu::create(recBtn, clearBtn, nullptr);
        menu->alignItemsHorizontallyWithPadding(16.f);
        menu->setPosition({ winSize.width / 2.f, 48.f });
        m_mainLayer->addChild(menu);

        return true;
    }

    void refreshUI() {
        if (m_statusLabel) {
            m_statusLabel->setString(g_gdrec.isRecording ? "Status: RECORDING" : "Status: IDLE");
            m_statusLabel->setColor(
                g_gdrec.isRecording ? ccColor3B{ 255, 80, 80 } : ccColor3B{ 255, 255, 255 }
            );
        }
        if (m_statsLabel) {
            auto statsText = fmt::format(
                "Clicks: {} | Attempts: {}",
                g_gdrec.clicks.size(),
                g_gdrec.lastAttempts
            );
            m_statsLabel->setString(statsText.c_str());
        }
    }

    void onToggleRecord(CCObject*) {
        g_gdrec.isRecording = !g_gdrec.isRecording;
        refreshUI();
        Notification::create(
            g_gdrec.isRecording ? "GdRec: Recording started" : "GdRec: Recording stopped",
            NotificationIcon::Info
        )->show();
    }

    void onClear(CCObject*) {
        g_gdrec.clicks.clear();
        g_gdrec.isRecording = false;
        refreshUI();
        Notification::create("GdRec: Clicks cleared", NotificationIcon::Success)->show();
    }

public:
    static GdRecPopup* create() {
        auto ret = new GdRecPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class GdRecOverlay : public CCLayer {
protected:
    CCMenu* m_menu = nullptr;
    CCMenuItemSpriteExtra* m_recBtn = nullptr;
    CCMenuItemSpriteExtra* m_cfgBtn = nullptr;
    bool m_dragging = false;
    CCPoint m_dragOffset;

    bool init() override {
        if (!CCLayer::init()) return false;

        this->setTouchEnabled(true);
        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchPriority(-500);

        auto winSize = CCDirector::get()->getWinSize();

        auto recSpr = ButtonSprite::create("REC", "bigFont.fnt", "GJ_button_01.png", 0.55f);
        m_recBtn = CCMenuItemSpriteExtra::create(
            recSpr,
            this,
            menu_selector(GdRecOverlay::onRecPressed)
        );

        auto cfgSpr = ButtonSprite::create("UI", "bigFont.fnt", "GJ_button_04.png", 0.55f);
        m_cfgBtn = CCMenuItemSpriteExtra::create(
            cfgSpr,
            this,
            menu_selector(GdRecOverlay::onOpenMenu)
        );

        m_menu = CCMenu::create(m_recBtn, m_cfgBtn, nullptr);
        m_menu->alignItemsVerticallyWithPadding(8.f);
        m_menu->setPosition({ winSize.width - 55.f, winSize.height - 95.f });
        this->addChild(m_menu);

        return true;
    }

    void onRecPressed(CCObject*) {
        g_gdrec.isRecording = !g_gdrec.isRecording;
        Notification::create(
            g_gdrec.isRecording ? "GdRec: REC ON" : "GdRec: REC OFF",
            NotificationIcon::Info
        )->show();
    }

    void onOpenMenu(CCObject*) {
        if (auto popup = GdRecPopup::create()) {
            popup->show();
        }
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
        if (!m_menu || !this->isVisible()) return false;
        CCPoint localPt = m_menu->convertToNodeSpace(touch->getLocation());
        CCRect bounds = CCRectMake(-40.f, -60.f, 80.f, 120.f);
        if (bounds.containsPoint(localPt)) {
            m_dragOffset = m_menu->getPosition() - touch->getLocation();
            m_dragging = true;
            return true;
        }
        return false;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
        if (!m_dragging || !m_menu) return;
        m_menu->setPosition(touch->getLocation() + m_dragOffset);
    }

    void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
        m_dragging = false;
    }

public:
    static GdRecOverlay* create() {
        auto ret = new GdRecOverlay();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(MyPlayLayer, PlayLayer) {
    struct Fields {
        GdRecOverlay* m_overlay = nullptr;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        m_fields->m_overlay = GdRecOverlay::create();
        if (m_fields->m_overlay) {
            this->addChild(m_fields->m_overlay, 100);
        }

        return true;
    }

    void update(float dt) {
        PlayLayer::update(dt);
        g_gdrec.lastAttempts = this->m_attempts;
    }
}; 
