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
        ccColor3B baseColor   = {18, 16, 42};
        ccColor3B detailColor = {75, 45, 175};
        ccColor3B glowColor   = {120, 230, 255};
        bool glowBlending     = true;
    };

    StyleSettings g_settings;

    constexpr float GRID_SIZE = 30.0f;

    constexpr int CH_BASE   = 901;
    constexpr int CH_DETAIL = 902;
    constexpr int CH_GLOW   = 903;

    constexpr int ID_SOLID_BLOCK  = 211;
    constexpr int ID_TECH_BLOCK_A = 506;
    constexpr int ID_TECH_BLOCK_B = 507;
    constexpr int ID_CORE_DIAMOND = 915;
    constexpr int ID_THIN_LINE    = 1753;
    constexpr int ID_EDGE_GLOW    = 1888;
    constexpr int ID_CORNER_GLOW  = 1887;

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

        // Color presets
        const std::vector<Preset> presets = {
            {"Cyan",    {12, 24, 48},  {24, 110, 165}, {110, 245, 255}},
            {"Violet",  {28, 12, 52},  {115, 40, 185}, {235, 130, 255}},
            {"Gold",    {48, 22, 8},   {175, 95, 20},  {255, 225, 110}},
            {"Crimson", {48, 10, 18},  {170, 30, 55},  {255, 135, 150}},
            {"Emerald", {10, 42, 28},  {25, 150, 95},  {130, 255, 190}},
            {"Ice",     {24, 28, 38},  {95, 110, 135}, {235, 245, 255}}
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

        addColorRow("Base Fill",    &g_settings.baseColor,   origin.x, origin.y + boxSize.height - 156.f, m_baseSwatch,   menu, 100);
        addColorRow("Inner Detail", &g_settings.detailColor, origin.x, origin.y + boxSize.height - 188.f, m_detailSwatch, menu, 200);
        addColorRow("Glow / Rim",   &g_settings.glowColor,   origin.x, origin.y + boxSize.height - 220.f, m_glowSwatch,   menu, 300);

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
            case 0: g_settings.baseColor = {12, 24, 48};  g_settings.detailColor = {24, 110, 165}; g_settings.glowColor = {110, 245, 255}; break;
            case 1: g_settings.baseColor = {28, 12, 52};  g_settings.detailColor = {115, 40, 185}; g_settings.glowColor = {235, 130, 255}; break;
            case 2: g_settings.baseColor = {48, 22, 8};   g_settings.detailColor = {175, 95, 20};  g_settings.glowColor = {255, 225, 110}; break;
            case 3: g_settings.baseColor = {48, 10, 18};  g_settings.detailColor = {170, 30, 55};  g_settings.glowColor = {255, 135, 150}; break;
            case 4: g_settings.baseColor = {10, 42, 28};  g_settings.detailColor = {25, 150, 95};  g_settings.glowColor = {130, 255, 190}; break;
            case 5: g_settings.baseColor = {24, 28, 38};  g_settings.detailColor = {95, 110, 135}; g_settings.glowColor = {235, 245, 255}; break;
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
        auto step = [](GLubyte& v) { v = static_cast<GLubyte>((v + 42) % 256); };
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

    void applyPaletteToLevel() {
        auto* effectMgr = m_editorLayer->m_levelSettings->m_effectManager;
        if (!effectMgr) return;

        auto configureChannel = [&](int id, ccColor3B col, bool blending) {
            if (auto* action = effectMgr->getColorAction(id)) {
                action->m_fromColor = col;
                action->m_toColor = col;
                action->m_blending = blending;
                action->m_fromOpacity = 1.0f;
                action->m_toOpacity = 1.0f;
            }
        };

        configureChannel(CH_BASE,   g_settings.baseColor,   false);
        configureChannel(CH_DETAIL, g_settings.detailColor, false);
        configureChannel(CH_GLOW,   g_settings.glowColor,   g_settings.glowBlending);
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

    GameObject* spawn(int id, CCPoint pos, float rot, float scale, int zOrder, int colorID) {
        auto* obj = m_editorLayer->createObject(id, pos, false);
        if (!obj) return nullptr;
        obj->setRotation(rot);
        obj->setScale(scale);
        obj->setZOrder(zOrder);
        if (obj->m_baseColor)   obj->m_baseColor->m_colorID = colorID;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = colorID;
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

        applyPaletteToLevel();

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

            // Base fill across all styles
            spawn(ID_SOLID_BLOCK, c, 0.0f, 1.0f, -4, CH_BASE);

            // Style-specific interior block design
            switch (g_settings.style) {
                case DesignStyle::Tech: {
                    spawn(ID_SOLID_BLOCK, c, 0.0f, 0.80f, -2, CH_DETAIL);
                    spawn(checker ? ID_TECH_BLOCK_A : ID_TECH_BLOCK_B, c, checker ? 0.0f : 90.0f, 0.72f, -1, CH_BASE);
                    spawn(ID_THIN_LINE, c, 45.0f,  0.66f, 0, CH_DETAIL);
                    spawn(ID_THIN_LINE, c, -45.0f, 0.66f, 0, CH_DETAIL);
                    spawn(ID_CORE_DIAMOND, c, 45.0f, 0.38f, 1, CH_GLOW);
                    spawn(ID_SOLID_BLOCK, c, 0.0f, 0.16f, 2, CH_BASE);
                    break;
                }
                case DesignStyle::Neon: {
                    spawn(ID_SOLID_BLOCK, c, 0.0f, 0.74f, -2, CH_DETAIL);
                    spawn(ID_CORE_DIAMOND, c, checker ? 0.0f : 45.0f, 0.52f, 0, CH_GLOW);
                    spawn(ID_EDGE_GLOW, c, 0.0f, 0.55f, 1, CH_GLOW);
                    spawn(ID_EDGE_GLOW, c, 90.0f, 0.55f, 1, CH_GLOW);
                    break;
                }
                case DesignStyle::Modern: {
                    spawn(ID_SOLID_BLOCK, c, 0.0f, 0.76f, -2, CH_DETAIL);
                    spawn(ID_CORE_DIAMOND, c, 0.0f, 0.34f, 0, CH_GLOW);
                    break;
                }
                case DesignStyle::Classic:
                default: {
                    spawn(ID_SOLID_BLOCK, c, 0.0f, 0.78f, -2, CH_DETAIL);
                    spawn(checker ? ID_TECH_BLOCK_A : ID_TECH_BLOCK_B, c, checker ? 0.0f : 90.0f, 0.68f, -1, CH_BASE);
                    spawn(ID_THIN_LINE, c, 45.0f,  0.60f, 0, CH_DETAIL);
                    spawn(ID_THIN_LINE, c, -45.0f, 0.60f, 0, CH_DETAIL);
                    spawn(ID_CORE_DIAMOND, c, checker ? 0.0f : 45.0f, 0.42f, 1, CH_GLOW);
                    break;
                }
            }

            float glowScale = (g_settings.style == DesignStyle::Neon) ? 0.68f
                            : (g_settings.style == DesignStyle::Modern) ? 0.42f
                            : 0.52f;

            // Exposed edges
            if (!nb.n) addEdge({c.x, c.y + half}, {c.x, c.y + bevel}, {c.x, c.y + inner}, 0.0f, glowScale);
            if (!nb.s) addEdge({c.x, c.y - half}, {c.x, c.y - bevel}, {c.x, c.y - inner}, 180.0f, glowScale);
            if (!nb.w) addEdge({c.x - half, c.y}, {c.x - bevel, c.y}, {c.x - inner, c.y}, 270.0f, glowScale);
            if (!nb.e) addEdge({c.x + half, c.y}, {c.x + bevel, c.y}, {c.x + inner, c.y}, 90.0f, glowScale);

            // Outer & inner corners
            if (!nb.n && !nb.e) addCorner({c.x + half, c.y + half}, 45.0f,  glowScale);
            if (!nb.n && !nb.w) addCorner({c.x - half, c.y + half}, 315.0f, glowScale);
            if (!nb.s && !nb.e) addCorner({c.x + half, c.y - half}, 135.0f, glowScale);
            if (!nb.s && !nb.w) addCorner({c.x - half, c.y - half}, 225.0f, glowScale);

            if (nb.n && nb.e && !nb.ne) addCorner({c.x + half, c.y + half}, 45.0f,  glowScale * 0.8f);
            if (nb.n && nb.w && !nb.nw) addCorner({c.x - half, c.y + half}, 315.0f, glowScale * 0.8f);
            if (nb.s && nb.e && !nb.se) addCorner({c.x + half, c.y - half}, 135.0f, glowScale * 0.8f);
            if (nb.s && nb.w && !nb.sw) addCorner({c.x - half, c.y - half}, 225.0f, glowScale * 0.8f);
        }

        m_editorLayer->updateOptions();
        Notification::create(
            fmt::format("Applied {} Glow Style", styleName(g_settings.style)),
            NotificationIcon::Success
        )->show();
    }

    void addEdge(CCPoint outerPos, CCPoint bevelPos, CCPoint innerPos, float rot, float glowScale) {
        spawn(ID_THIN_LINE, outerPos, rot, 1.0f, 4, CH_GLOW);
        if (g_settings.style != DesignStyle::Modern) {
            spawn(ID_THIN_LINE, bevelPos, rot, 0.82f, 3, CH_DETAIL);
            spawn(ID_THIN_LINE, innerPos, rot, 0.52f, 3, CH_GLOW);
        }
        spawn(ID_EDGE_GLOW, outerPos, rot, glowScale, 5, CH_GLOW);
    }

    void addCorner(CCPoint pos, float rot, float glowScale) {
        if (g_settings.style != DesignStyle::Modern) {
            spawn(ID_CORE_DIAMOND, pos, rot, 0.34f, 6, CH_GLOW);
            spawn(ID_SOLID_BLOCK,  pos, rot, 0.14f, 7, CH_BASE);
        }
        spawn(ID_CORNER_GLOW, pos, rot, glowScale, 8, CH_GLOW);
    }
};
