#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <cmath>
#include <functional>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

namespace {
    enum class DesignStyle {
        Classic = 0,
        Tech    = 1,
        Neon    = 2,
        Modern  = 3
    };

    struct GridCoord {
        int x;
        int y;
        bool operator==(const GridCoord& other) const {
            return x == other.x && y == other.y;
        }
    };

    struct GridCoordHash {
        size_t operator()(const GridCoord& c) const {
            return std::hash<int>()(c.x) ^ (std::hash<int>()(c.y) << 1);
        }
    };

    struct NeighborMap {
        bool n, s, e, w;
        bool ne, nw, se, sw;
    };

    struct StyleSettings {
        DesignStyle style   = DesignStyle::Classic;
        ccColor3B baseColor   = {6, 6, 14};
        ccColor3B detailColor = {26, 16, 64};
        ccColor3B glowColor   = {55, 195, 235};
        bool glowBlending     = true;
    };

    StyleSettings g_settings;

    constexpr float GRID_SIZE = 30.0f;

    // Color channels (901, 902, 903) — updated directly without spawning color triggers
    constexpr int CH_BASE   = 901;
    constexpr int CH_DETAIL = 902;
    constexpr int CH_GLOW   = 903;

    // GD object IDs: solid fills, tech/line pieces, and line/edge glow (no circular glow)
    constexpr int ID_SOLID_BLOCK  = 211;
    constexpr int ID_TECH_BLOCK_A = 506;
    constexpr int ID_TECH_BLOCK_B = 507;
    constexpr int ID_THIN_LINE    = 1753;
    constexpr int ID_EDGE_GLOW    = 1888;

    const char* styleName(DesignStyle s) {
        switch (s) {
            case DesignStyle::Tech:   return "Tech";
            case DesignStyle::Neon:   return "Neon";
            case DesignStyle::Modern: return "Modern";
            default:                  return "Classic";
        }
    }
}

class GlowStylePopup : public FLAlertLayer {
protected:
    std::function<void()> m_onApply;
    CCLayerColor* m_baseSwatch = nullptr;
    CCLayerColor* m_detailSwatch = nullptr;
    CCLayerColor* m_glowSwatch = nullptr;
    CCLabelBMFont* m_styleLabel = nullptr;
    CCMenuItemToggler* m_blendToggle = nullptr;

    struct Preset {
        const char* name;
        ccColor3B base;
        ccColor3B detail;
        ccColor3B glow;
    };

    bool init(std::function<void()> onApply) {
        if (!FLAlertLayer::init(100)) return false;
        m_onApply = std::move(onApply);

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        CCSize boxSize = {360.f, 285.f};

        m_mainLayer->removeAllChildren();

        auto bg = CCScale9Sprite::create("GJ_square01.png");
        bg->setContentSize(boxSize);
        bg->setPosition(winSize / 2);
        bg->setColor({32, 32, 42});
        m_mainLayer->addChild(bg);

        CCPoint origin = {winSize.width / 2 - boxSize.width / 2, winSize.height / 2 - boxSize.height / 2};

        auto title = CCLabelBMFont::create("Glow Style Builder", "goldFont.fnt");
        title->setScale(0.75f);
        title->setPosition({origin.x + boxSize.width / 2, origin.y + boxSize.height - 22.f});
        m_mainLayer->addChild(title);

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);

        auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        closeSpr->setScale(0.75f);
        auto closeBtn = CCMenuItemSpriteExtra::create(closeSpr, this, menu_selector(GlowStylePopup::onCloseBtn));
        closeBtn->setPosition({origin.x + boxSize.width - 14.f, origin.y + boxSize.height - 14.f});
        menu->addChild(closeBtn);

        // Style selector row
        auto styleTitle = CCLabelBMFont::create("Style:", "bigFont.fnt");
        styleTitle->setScale(0.45f);
        styleTitle->setAnchorPoint({0.f, 0.5f});
        styleTitle->setPosition({origin.x + 26.f, origin.y + boxSize.height - 56.f});
        m_mainLayer->addChild(styleTitle);

        m_styleLabel = CCLabelBMFont::create(styleName(g_settings.style), "bigFont.fnt");
        m_styleLabel->setScale(0.45f);
        m_styleLabel->setPosition({origin.x + 128.f, origin.y + boxSize.height - 56.f});
        m_mainLayer->addChild(m_styleLabel);

        auto prevSpr = ButtonSprite::create("<", 24, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.45f);
        auto prevBtn = CCMenuItemSpriteExtra::create(prevSpr, this, menu_selector(GlowStylePopup::onPrevStyle));
        prevBtn->setPosition({origin.x + 86.f, origin.y + boxSize.height - 56.f});
        menu->addChild(prevBtn);

        auto nextSpr = ButtonSprite::create(">", 24, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.45f);
        auto nextBtn = CCMenuItemSpriteExtra::create(nextSpr, this, menu_selector(GlowStylePopup::onNextStyle));
        nextBtn->setPosition({origin.x + 174.f, origin.y + boxSize.height - 56.f});
        menu->addChild(nextBtn);

        // High-contrast dark color presets
        const std::vector<Preset> presets = {
            {"Abyss",   {4, 10, 20},  {14, 52, 86},  {45, 205, 235}},
            {"Void",    {12, 4, 24},  {52, 16, 92},  {185, 70, 235}},
            {"Ember",   {20, 8, 2},   {85, 36, 8},   {235, 155, 45}},
            {"Crimson", {22, 4, 8},   {82, 12, 24},  {230, 65, 95}},
            {"Moss",    {4, 18, 12},  {10, 68, 42},  {65, 220, 140}},
            {"Shadow",  {8, 9, 14},   {34, 38, 52},  {150, 175, 210}}
        };

        for (size_t i = 0; i < presets.size(); ++i) {
            const auto& p = presets[i];
            auto spr = ButtonSprite::create(p.name, 58, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.42f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GlowStylePopup::onPreset));
            btn->setTag(static_cast<int>(i));
            float col = static_cast<float>(i % 3) - 1.0f;
            float row = static_cast<float>(i / 3);
            btn->setPosition({origin.x + boxSize.width / 2 + col * 106.f, origin.y + boxSize.height - 90.f - row * 28.f});
            menu->addChild(btn);
        }

        addColorRow("Ch 901 Base",   &g_settings.baseColor,   origin.x, origin.y + boxSize.height - 156.f, m_baseSwatch,   menu, 100);
        addColorRow("Ch 902 Detail", &g_settings.detailColor, origin.x, origin.y + boxSize.height - 188.f, m_detailSwatch, menu, 200);
        addColorRow("Ch 903 Glow",   &g_settings.glowColor,   origin.x, origin.y + boxSize.height - 220.f, m_glowSwatch,   menu, 300);

        m_blendToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(GlowStylePopup::onToggleBlend), 0.7f
        );
        m_blendToggle->toggle(g_settings.glowBlending);
        m_blendToggle->setPosition({origin.x + boxSize.width / 2 - 55.f, origin.y + 58.f});
        menu->addChild(m_blendToggle);

        auto blendLbl = CCLabelBMFont::create("Glow Blending", "bigFont.fnt");
        blendLbl->setScale(0.42f);
        blendLbl->setAnchorPoint({0.f, 0.5f});
        blendLbl->setPosition({origin.x + boxSize.width / 2 - 36.f, origin.y + 58.f});
        m_mainLayer->addChild(blendLbl);

        auto applySpr = ButtonSprite::create("Apply Design", "bigFont.fnt", "GJ_button_01.png", 0.75f);
        auto applyBtn = CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(GlowStylePopup::onConfirm));
        applyBtn->setPosition({origin.x + boxSize.width / 2, origin.y + 26.f});
        menu->addChild(applyBtn);

        refreshUI();
        return true;
    }

    bool setup() {
        return true;
    }

    void addColorRow(const char* label, ccColor3B* target, float ox, float y, CCLayerColor*& swatchOut, CCMenu* menu, int tagBase) {
        auto lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setScale(0.42f);
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({ox + 26.f, y});
        m_mainLayer->addChild(lbl);

        swatchOut = CCLayerColor::create({target->r, target->g, target->b, 255}, 26.f, 20.f);
        swatchOut->setPosition({ox + 140.f, y - 10.f});
        m_mainLayer->addChild(swatchOut);

        const char* chNames[3] = {"R+", "G+", "B+"};
        for (int c = 0; c < 3; ++c) {
            auto spr = ButtonSprite::create(chNames[c], 26, true, "bigFont.fnt", "GJ_button_05.png", 20.f, 0.4f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GlowStylePopup::onStepChannel));
            btn->setTag(tagBase + c);
            btn->setPosition({ox + 195.f + c * 42.f, y});
            menu->addChild(btn);
        }
    }

    void onPrevStyle(CCObject*) {
        int cur = static_cast<int>(g_settings.style);
        g_settings.style = static_cast<DesignStyle>((cur + 3) % 4);
        refreshUI();
    }

    void onNextStyle(CCObject*) {
        int cur = static_cast<int>(g_settings.style);
        g_settings.style = static_cast<DesignStyle>((cur + 1) % 4);
        refreshUI();
    }

    void onPreset(CCObject* sender) {
        switch (sender->getTag()) {
            case 0: g_settings.baseColor = {4, 10, 20};  g_settings.detailColor = {14, 52, 86};  g_settings.glowColor = {45, 205, 235}; break;
            case 1: g_settings.baseColor = {12, 4, 24};  g_settings.detailColor = {52, 16, 92};  g_settings.glowColor = {185, 70, 235}; break;
            case 2: g_settings.baseColor = {20, 8, 2};   g_settings.detailColor = {85, 36, 8};   g_settings.glowColor = {235, 155, 45}; break;
            case 3: g_settings.baseColor = {22, 4, 8};   g_settings.detailColor = {82, 12, 24};  g_settings.glowColor = {230, 65, 95}; break;
            case 4: g_settings.baseColor = {4, 18, 12};  g_settings.detailColor = {10, 68, 42};  g_settings.glowColor = {65, 220, 140}; break;
            case 5: g_settings.baseColor = {8, 9, 14};   g_settings.detailColor = {34, 38, 52};  g_settings.glowColor = {150, 175, 210}; break;
        }
        refreshUI();
    }

    void onStepChannel(CCObject* sender) {
        int tag = sender->getTag();
        ccColor3B* target = nullptr;
        if (tag >= 100 && tag < 200) target = &g_settings.baseColor;
        else if (tag >= 200 && tag < 300) target = &g_settings.detailColor;
        else target = &g_settings.glowColor;

        int comp = tag % 100;
        auto step = [](GLubyte& v) { v = static_cast<GLubyte>((v + 36) % 256); };
        if (comp == 0) step(target->r);
        if (comp == 1) step(target->g);
        if (comp == 2) step(target->b);
        refreshUI();
    }

    void onToggleBlend(CCObject*) {
        g_settings.glowBlending = !g_settings.glowBlending;
    }

    void refreshUI() {
        if (m_styleLabel)   m_styleLabel->setString(styleName(g_settings.style));
        if (m_baseSwatch)   m_baseSwatch->setColor(g_settings.baseColor);
        if (m_detailSwatch) m_detailSwatch->setColor(g_settings.detailColor);
        if (m_glowSwatch)   m_glowSwatch->setColor(g_settings.glowColor);
    }

    void onCloseBtn(CCObject*) {
        this->keyBackClicked();
    }

    void onConfirm(CCObject*) {
        this->keyBackClicked();
        if (m_onApply) m_onApply();
    }

public:
    static GlowStylePopup* create(std::function<void()> onApply) {
        auto ret = new GlowStylePopup();
        if (ret && ret->init(std::move(onApply))) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(GlowDesignEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto sprite = CCSprite::createWithSpriteFrameName("GJ_paintBtn_001.png");
        if (sprite) {
            sprite->setScale(0.7f);
            auto btn = CCMenuItemSpriteExtra::create(
                sprite,
                this,
                menu_selector(GlowDesignEditorUI::onOpenGlowStyle)
            );
            if (auto menu = this->getChildByID("editor-buttons-menu")) {
                menu->addChild(btn);
                menu->updateLayout();
            }
        }

        return true;
    }

    // Apply colors directly to level color channels (901, 902, 903) — no color triggers
    void applyChannelsToLevel() {
        auto* effectMgr = m_editorLayer->m_levelSettings->m_effectManager;
        if (!effectMgr) return;

        auto setChannel = [&](int channelID, ccColor3B col, bool blending) {
            if (auto* action = effectMgr->getColorAction(channelID)) {
                action->m_fromColor = col;
                action->m_toColor = col;
                action->m_blending = blending;
                action->m_fromOpacity = 1.0f;
                action->m_toOpacity = 1.0f;
            }
        };

        setChannel(CH_BASE,   g_settings.baseColor,   false);
        setChannel(CH_DETAIL, g_settings.detailColor, false);
        setChannel(CH_GLOW,   g_settings.glowColor,   g_settings.glowBlending);
    }

    NeighborMap getNeighbors(int gx, int gy, const std::unordered_set<GridCoord, GridCoordHash>& occupied) {
        auto has = [&](int dx, int dy) {
            return occupied.contains({gx + dx, gy + dy});
        };
        return {
            has(0, 1),   // n
            has(0, -1),  // s
            has(1, 0),   // e
            has(-1, 0),  // w
            has(1, 1),   // ne
            has(-1, 1),  // nw
            has(1, -1),  // se
            has(-1, -1)  // sw
        };
    }

    GameObject* spawn(int id, CCPoint pos, float rot, float scale, int zOrder, int colorChannelID) {
        auto* obj = m_editorLayer->createObject(id, pos, false);
        if (!obj) return nullptr;
        obj->setRotation(rot);
        obj->setScale(scale);
        obj->setZOrder(zOrder);
        if (obj->m_baseColor)   obj->m_baseColor->m_colorID = colorChannelID;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = colorChannelID;
        return obj;
    }

    void onOpenGlowStyle(CCObject*) {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("Glow Style", "Select blocks first.", "OK")->show();
            return;
        }

        GlowStylePopup::create([this]() {
            this->buildStyledBlockDesign();
        })->show();
    }

    void buildStyledBlockDesign() {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) return;

        applyChannelsToLevel();

        std::unordered_set<GridCoord, GridCoordHash> occupied;
        std::vector<GridCoord> cells;

        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            if (!obj) continue;
            CCPoint pos = obj->getPosition();
            int gx = static_cast<int>(std::round(pos.x / GRID_SIZE));
            int gy = static_cast<int>(std::round(pos.y / GRID_SIZE));
            if (occupied.insert({gx, gy}).second) {
                cells.push_back({gx, gy});
            }
        }

        const float half  = GRID_SIZE * 0.5f;
        const float bevel = GRID_SIZE * 0.34f;
        const float inner = GRID_SIZE * 0.22f;

        for (const auto& cell : cells) {
            CCPoint c = {cell.x * GRID_SIZE, cell.y * GRID_SIZE};
            NeighborMap nb = getNeighbors(cell.x, cell.y, occupied);
            bool checker = ((cell.x + cell.y) & 1) == 0;

            // Deep base fill on Channel 901
            spawn(ID_SOLID_BLOCK, c, 0.0f, 1.0f, -4, CH_BASE);

            // High-contrast interior styling using lines and dark detail blocks
            switch (g_settings.style) {
                case DesignStyle::Tech: {
                    spawn(ID_SOLID_BLOCK, c, 0.0f, 0.78f, -2, CH_DETAIL);
                    spawn(checker ? ID_TECH_BLOCK_A : ID_TECH_BLOCK_B, c, checker ? 0.0f : 90.0f, 0.70f, -1, CH_BASE);
                    spawn(ID_THIN_LINE, c, 45.0f,  0.72f, 1, CH_GLOW);
                    spawn(ID_THIN_LINE, c, -45.0f, 0.72f, 1, CH_GLOW);
                    spawn(ID_SOLID_BLOCK, c, 0.0f, 0.20f, 2, CH_BASE);
                    break;
                }
                case DesignStyle::Neon: {
                    spawn(ID_SOLID_BLOCK, c, 0.0f, 0.76f, -2, CH_BASE);
                    spawn(ID_THIN_LINE, c, 0.0f,  0.80f, 1, CH_GLOW);
                    spawn(ID_THIN_LINE, c, 90.0f, 0.80f, 1, CH_GLOW);
                    spawn(ID_EDGE_GLOW, c, checker ? 0.0f : 90.0f, 0.50f, 2, CH_GLOW);
                    break;
                }
                case DesignStyle::Modern: {
                    spawn(ID_SOLID_BLOCK, c, 0.0f, 0.78f, -2, CH_DETAIL);
                    spawn(ID_THIN_LINE, c, checker ? 0.0f : 90.0f, 0.65f, 1, CH_GLOW);
                    break;
                }
                case DesignStyle::Classic:
                default: {
                    spawn(ID_SOLID_BLOCK, c, 0.0f, 0.78f, -2, CH_DETAIL);
                    spawn(checker ? ID_TECH_BLOCK_A : ID_TECH_BLOCK_B, c, checker ? 0.0f : 90.0f, 0.68f, -1, CH_BASE);
                    spawn(ID_THIN_LINE, c, 45.0f,  0.64f, 1, CH_GLOW);
                    spawn(ID_THIN_LINE, c, -45.0f, 0.64f, 1, CH_GLOW);
                    break;
                }
            }

            float lineGlowScale = (g_settings.style == DesignStyle::Neon) ? 0.58f
                                : (g_settings.style == DesignStyle::Modern) ? 0.36f
                                : 0.46f;

            // Line glow along exposed edges
            if (!nb.n) addLineEdge({c.x, c.y + half}, {c.x, c.y + bevel}, {c.x, c.y + inner}, 0.0f, lineGlowScale);
            if (!nb.s) addLineEdge({c.x, c.y - half}, {c.x, c.y - bevel}, {c.x, c.y - inner}, 180.0f, lineGlowScale);
            if (!nb.w) addLineEdge({c.x - half, c.y}, {c.x - bevel, c.y}, {c.x - inner, c.y}, 270.0f, lineGlowScale);
            if (!nb.e) addLineEdge({c.x + half, c.y}, {c.x + bevel, c.y}, {c.x + inner, c.y}, 90.0f, lineGlowScale);

            // Crisp line-cap intersections at exposed corners (instead of circular glow)
            if (!nb.n && !nb.e) addLineCorner({c.x + half, c.y + half}, 45.0f,  lineGlowScale);
            if (!nb.n && !nb.w) addLineCorner({c.x - half, c.y + half}, 315.0f, lineGlowScale);
            if (!nb.s && !nb.e) addLineCorner({c.x + half, c.y - half}, 135.0f, lineGlowScale);
            if (!nb.s && !nb.w) addLineCorner({c.x - half, c.y - half}, 225.0f, lineGlowScale);

            if (nb.n && nb.e && !nb.ne) addLineCorner({c.x + half, c.y + half}, 45.0f,  lineGlowScale * 0.8f);
            if (nb.n && nb.w && !nb.nw) addLineCorner({c.x - half, c.y + half}, 315.0f, lineGlowScale * 0.8f);
            if (nb.s && nb.e && !nb.se) addLineCorner({c.x + half, c.y - half}, 135.0f, lineGlowScale * 0.8f);
            if (nb.s && nb.w && !nb.sw) addLineCorner({c.x - half, c.y - half}, 225.0f, lineGlowScale * 0.8f);
        }

        m_editorLayer->updateOptions();
        Notification::create(
            fmt::format("Applied {} Glow Style (Ch 901-903)", styleName(g_settings.style)),
            NotificationIcon::Success
        )->show();
    }

    void addLineEdge(CCPoint outerPos, CCPoint bevelPos, CCPoint innerPos, float rot, float glowScale) {
        spawn(ID_THIN_LINE, outerPos, rot, 1.0f, 4, CH_GLOW);
        if (g_settings.style != DesignStyle::Modern) {
            spawn(ID_THIN_LINE, bevelPos, rot, 0.82f, 3, CH_DETAIL);
            spawn(ID_THIN_LINE, innerPos, rot, 0.52f, 3, CH_GLOW);
        }
        spawn(ID_EDGE_GLOW, outerPos, rot, glowScale, 5, CH_GLOW);
    }

    void addLineCorner(CCPoint pos, float rot, float glowScale) {
        spawn(ID_THIN_LINE, pos, rot, 0.45f, 5, CH_GLOW);
        if (g_settings.style != DesignStyle::Modern) {
            spawn(ID_THIN_LINE, pos, rot + 90.0f, 0.35f, 5, CH_DETAIL);
        }
        spawn(ID_EDGE_GLOW, pos, rot, glowScale * 0.75f, 6, CH_GLOW);
    }
};
