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
        DesignStyle style   = DesignStyle::Tech;
        ccColor3B baseColor   = {6, 8, 18};
        ccColor3B detailColor = {22, 16, 56};
        ccColor3B glowColor   = {48, 198, 240};
        bool glowBlending     = true;
    };

    StyleSettings g_settings;

    constexpr float GRID_SIZE = 30.0f;

    // Color channels (901, 902, 903) — updated directly without spawning color triggers
    constexpr int CH_BASE   = 901;
    constexpr int CH_DETAIL = 902;
    constexpr int CH_GLOW   = 903;

    // GD object IDs: solid block fills, tech/line segments, and linear/edge glow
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
        if (!FLAlertLayer::init(120)) return false;
        m_onApply = std::move(onApply);

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        CCSize boxSize = {396.f, 304.f};

        m_mainLayer->removeAllChildren();

        // Sleek dark outer frame + inner inset panel
        auto bg = CCScale9Sprite::create("GJ_square07.png");
        if (!bg) bg = CCScale9Sprite::create("GJ_square01.png");
        bg->setContentSize(boxSize);
        bg->setPosition(winSize / 2);
        bg->setColor({18, 20, 30});
        m_mainLayer->addChild(bg);

        CCPoint origin = {winSize.width / 2 - boxSize.width / 2, winSize.height / 2 - boxSize.height / 2};

        auto innerPanel = CCScale9Sprite::create("square02_small.png");
        if (innerPanel) {
            innerPanel->setContentSize({boxSize.width - 28.f, boxSize.height - 84.f});
            innerPanel->setPosition({origin.x + boxSize.width / 2, origin.y + boxSize.height / 2 + 6.f});
            innerPanel->setColor({10, 12, 20});
            innerPanel->setOpacity(190);
            m_mainLayer->addChild(innerPanel);
        }

        // Header
        auto title = CCLabelBMFont::create("GLOW LINE BUILDER", "goldFont.fnt");
        title->setScale(0.72f);
        title->setPosition({origin.x + boxSize.width / 2, origin.y + boxSize.height - 20.f});
        m_mainLayer->addChild(title);

        auto subTitle = CCLabelBMFont::create("CHANNELS 901 / 902 / 903  •  LINE GLOW", "bigFont.fnt");
        subTitle->setScale(0.28f);
        subTitle->setColor({120, 145, 185});
        subTitle->setPosition({origin.x + boxSize.width / 2, origin.y + boxSize.height - 36.f});
        m_mainLayer->addChild(subTitle);

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);

        auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        closeSpr->setScale(0.72f);
        auto closeBtn = CCMenuItemSpriteExtra::create(closeSpr, this, menu_selector(GlowStylePopup::onCloseBtn));
        closeBtn->setPosition({origin.x + boxSize.width - 12.f, origin.y + boxSize.height - 12.f});
        menu->addChild(closeBtn);

        // Style selector bar
        float styleY = origin.y + boxSize.height - 62.f;
        auto styleTitle = CCLabelBMFont::create("STYLE", "bigFont.fnt");
        styleTitle->setScale(0.38f);
        styleTitle->setColor({155, 175, 210});
        styleTitle->setAnchorPoint({0.f, 0.5f});
        styleTitle->setPosition({origin.x + 28.f, styleY});
        m_mainLayer->addChild(styleTitle);

        auto prevSpr = ButtonSprite::create("<", 24, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.42f);
        auto prevBtn = CCMenuItemSpriteExtra::create(prevSpr, this, menu_selector(GlowStylePopup::onPrevStyle));
        prevBtn->setPosition({origin.x + 96.f, styleY});
        menu->addChild(prevBtn);

        m_styleLabel = CCLabelBMFont::create(styleName(g_settings.style), "bigFont.fnt");
        m_styleLabel->setScale(0.44f);
        m_styleLabel->setColor({95, 225, 255});
        m_styleLabel->setPosition({origin.x + 146.f, styleY});
        m_mainLayer->addChild(m_styleLabel);

        auto nextSpr = ButtonSprite::create(">", 24, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.42f);
        auto nextBtn = CCMenuItemSpriteExtra::create(nextSpr, this, menu_selector(GlowStylePopup::onNextStyle));
        nextBtn->setPosition({origin.x + 196.f, styleY});
        menu->addChild(nextBtn);

        // Sleek dark-contrast presets
        const std::vector<Preset> presets = {
            {"Cyber",   {5, 10, 22},  {16, 56, 94},  {45, 215, 245}},
            {"Synth",   {14, 5, 26},  {58, 18, 98},  {210, 75, 235}},
            {"Ember",   {22, 8, 3},   {92, 34, 10},  {240, 155, 55}},
            {"Crimson", {24, 5, 10},  {88, 14, 28},  {235, 70, 105}},
            {"Jade",    {5, 20, 14},  {12, 74, 48},  {70, 225, 150}},
            {"Nocturne",{8, 9, 15},   {34, 38, 56},  {165, 185, 220}}
        };

        for (size_t i = 0; i < presets.size(); ++i) {
            const auto& p = presets[i];
            auto spr = ButtonSprite::create(p.name, 56, true, "bigFont.fnt", "GJ_button_04.png", 21.f, 0.38f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GlowStylePopup::onPreset));
            btn->setTag(static_cast<int>(i));
            float col = static_cast<float>(i % 3) - 1.0f;
            float row = static_cast<float>(i / 3);
            btn->setPosition({origin.x + boxSize.width - 104.f + col * 66.f, styleY + 12.f - row * 25.f});
            menu->addChild(btn);
        }

        // Channel rows (901 Base, 902 Detail, 903 Glow)
        addColorRow("901 BASE",   &g_settings.baseColor,   origin.x, origin.y + boxSize.height - 126.f, m_baseSwatch,   menu, 100);
        addColorRow("902 DETAIL", &g_settings.detailColor, origin.x, origin.y + boxSize.height - 158.f, m_detailSwatch, menu, 200);
        addColorRow("903 GLOW",   &g_settings.glowColor,   origin.x, origin.y + boxSize.height - 190.f, m_glowSwatch,   menu, 300);

        // Bottom bar: Glow Blending toggle + Apply CTA
        float bottomY = origin.y + 30.f;
        m_blendToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(GlowStylePopup::onToggleBlend), 0.65f
        );
        m_blendToggle->toggle(g_settings.glowBlending);
        m_blendToggle->setPosition({origin.x + 42.f, bottomY});
        menu->addChild(m_blendToggle);

        auto blendLbl = CCLabelBMFont::create("ADDITIVE GLOW", "bigFont.fnt");
        blendLbl->setScale(0.36f);
        blendLbl->setColor({185, 200, 225});
        blendLbl->setAnchorPoint({0.f, 0.5f});
        blendLbl->setPosition({origin.x + 62.f, bottomY});
        m_mainLayer->addChild(blendLbl);

        auto applySpr = ButtonSprite::create("APPLY STYLE", "bigFont.fnt", "GJ_button_01.png", 0.72f);
        auto applyBtn = CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(GlowStylePopup::onConfirm));
        applyBtn->setPosition({origin.x + boxSize.width - 96.f, bottomY});
        menu->addChild(applyBtn);

        refreshUI();
        return true;
    }

    bool setup() {
        return true;
    }

    void addColorRow(const char* label, ccColor3B* target, float ox, float y, CCLayerColor*& swatchOut, CCMenu* menu, int tagBase) {
        auto lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setScale(0.38f);
        lbl->setColor({210, 220, 240});
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({ox + 28.f, y});
        m_mainLayer->addChild(lbl);

        auto swatchBorder = CCLayerColor::create({90, 105, 135, 255}, 30.f, 22.f);
        swatchBorder->setPosition({ox + 152.f, y - 11.f});
        m_mainLayer->addChild(swatchBorder);

        swatchOut = CCLayerColor::create({target->r, target->g, target->b, 255}, 26.f, 18.f);
        swatchOut->setPosition({ox + 154.f, y - 9.f});
        m_mainLayer->addChild(swatchOut);

        const char* chNames[3] = {"R+", "G+", "B+"};
        for (int c = 0; c < 3; ++c) {
            auto spr = ButtonSprite::create(chNames[c], 28, true, "bigFont.fnt", "GJ_button_05.png", 20.f, 0.38f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GlowStylePopup::onStepChannel));
            btn->setTag(tagBase + c);
            btn->setPosition({ox + 216.f + c * 46.f, y});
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
            case 0: g_settings.baseColor = {5, 10, 22};  g_settings.detailColor = {16, 56, 94};  g_settings.glowColor = {45, 215, 245}; break;
            case 1: g_settings.baseColor = {14, 5, 26};  g_settings.detailColor = {58, 18, 98};  g_settings.glowColor = {210, 75, 235}; break;
            case 2: g_settings.baseColor = {22, 8, 3};   g_settings.detailColor = {92, 34, 10};  g_settings.glowColor = {240, 155, 55}; break;
            case 3: g_settings.baseColor = {24, 5, 10};  g_settings.detailColor = {88, 14, 28};  g_settings.glowColor = {235, 70, 105}; break;
            case 4: g_settings.baseColor = {5, 20, 14};  g_settings.detailColor = {12, 74, 48};  g_settings.glowColor = {70, 225, 150}; break;
            case 5: g_settings.baseColor = {8, 9, 15};   g_settings.detailColor = {34, 38, 56};  g_settings.glowColor = {165, 185, 220}; break;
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

    GameObject* spawn(int id, CCPoint pos, float rot, float scaleX, float scaleY, int zOrder, int colorChannelID) {
        auto* obj = m_editorLayer->createObject(id, pos, false);
        if (!obj) return nullptr;
        obj->setRotation(rot);
        obj->setScaleX(scaleX);
        obj->setScaleY(scaleY);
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

        const float half = GRID_SIZE * 0.5f;

        for (const auto& cell : cells) {
            CCPoint c = {cell.x * GRID_SIZE, cell.y * GRID_SIZE};
            NeighborMap nb = getNeighbors(cell.x, cell.y, occupied);
            bool checker = ((cell.x + cell.y) & 1) == 0;

            // Dark base fill (901) + recessed detail block (902)
            spawn(ID_SOLID_BLOCK, c, 0.0f, 1.0f, 1.0f, -5, CH_BASE);
            spawn(ID_SOLID_BLOCK, c, 0.0f, 0.84f, 0.84f, -3, CH_DETAIL);

            // Interior geometric linework matching layered tech/circuit block art
            switch (g_settings.style) {
                case DesignStyle::Tech: {
                    spawn(checker ? ID_TECH_BLOCK_A : ID_TECH_BLOCK_B, c, checker ? 0.0f : 90.0f, 0.76f, 0.76f, -2, CH_DETAIL);
                    // Diagonal & cross line struts
                    spawn(ID_THIN_LINE, c, 45.0f,  0.85f, 0.85f, 1, CH_GLOW);
                    spawn(ID_THIN_LINE, c, -45.0f, 0.85f, 0.85f, 1, CH_GLOW);
                    // Stepped inner frame line
                    spawn(ID_THIN_LINE, {c.x, c.y + 6.5f}, 0.0f,  0.55f, 0.70f, 2, CH_GLOW);
                    spawn(ID_THIN_LINE, {c.x, c.y - 6.5f}, 0.0f,  0.55f, 0.70f, 2, CH_GLOW);
                    break;
                }
                case DesignStyle::Neon: {
                    // Sharp neon line grid & stretched linear glow bar
                    spawn(ID_THIN_LINE, c, 0.0f,  0.90f, 0.90f, 1, CH_GLOW);
                    spawn(ID_THIN_LINE, c, 90.0f, 0.90f, 0.90f, 1, CH_GLOW);
                    spawn(ID_EDGE_GLOW, c, checker ? 0.0f : 90.0f, 1.15f, 0.32f, 2, CH_GLOW);
                    break;
                }
                case DesignStyle::Modern: {
                    // Clean minimal line accent + circuit trace
                    spawn(ID_THIN_LINE, {c.x - 4.f, c.y}, 90.0f, 0.72f, 0.75f, 1, CH_GLOW);
                    spawn(ID_THIN_LINE, {c.x + 3.f, c.y + 4.f}, 0.0f, 0.45f, 0.70f, 1, CH_GLOW);
                    break;
                }
                case DesignStyle::Classic:
                default: {
                    spawn(checker ? ID_TECH_BLOCK_A : ID_TECH_BLOCK_B, c, checker ? 0.0f : 90.0f, 0.72f, 0.72f, -2, CH_DETAIL);
                    spawn(ID_THIN_LINE, c, 45.0f,  0.70f, 0.70f, 1, CH_GLOW);
                    spawn(ID_THIN_LINE, c, -45.0f, 0.70f, 0.70f, 1, CH_GLOW);
                    break;
                }
            }

            float glowLen   = (g_settings.style == DesignStyle::Neon) ? 1.25f
                            : (g_settings.style == DesignStyle::Modern) ? 0.85f
                            : 1.05f;
            float glowThick = (g_settings.style == DesignStyle::Neon) ? 0.36f : 0.24f;

            // Exposed edges: crisp outer rim line, inset border line, and stretched linear edge glow
            if (!nb.n) addEdgeLine({c.x, c.y + half}, {c.x, c.y + half - 5.5f}, 0.0f,   glowLen, glowThick, !nb.w, !nb.e);
            if (!nb.s) addEdgeLine({c.x, c.y - half}, {c.x, c.y - half + 5.5f}, 180.0f, glowLen, glowThick, !nb.e, !nb.w);
            if (!nb.w) addEdgeLine({c.x - half, c.y}, {c.x - half + 5.5f, c.y}, 270.0f, glowLen, glowThick, !nb.s, !nb.n);
            if (!nb.e) addEdgeLine({c.x + half, c.y}, {c.x + half - 5.5f, c.y}, 90.0f,  glowLen, glowThick, !nb.n, !nb.s);

            // Stepped/circuit line extensions on outer corners (matching reference screenshots)
            if (!nb.n && !nb.e && g_settings.style != DesignStyle::Modern) {
                spawn(ID_THIN_LINE, {c.x + half + 4.f, c.y + half}, 90.0f, 0.38f, 0.75f, 3, CH_GLOW);
            }
            if (!nb.s && !nb.w && g_settings.style != DesignStyle::Modern) {
                spawn(ID_THIN_LINE, {c.x - half - 4.f, c.y - half}, 90.0f, 0.38f, 0.75f, 3, CH_GLOW);
            }

            // Inner concave corners: crisp line turn instead of round blob
            if (nb.n && nb.e && !nb.ne) addInnerLineCorner({c.x + half, c.y + half}, 45.0f,  glowThick);
            if (nb.n && nb.w && !nb.nw) addInnerLineCorner({c.x - half, c.y + half}, 315.0f, glowThick);
            if (nb.s && nb.e && !nb.se) addInnerLineCorner({c.x + half, c.y - half}, 135.0f, glowThick);
            if (nb.s && nb.w && !nb.sw) addInnerLineCorner({c.x - half, c.y - half}, 225.0f, glowThick);
        }

        m_editorLayer->updateOptions();
        Notification::create(
            fmt::format("Applied {} Line Glow (Ch 901-903)", styleName(g_settings.style)),
            NotificationIcon::Success
        )->show();
    }

    void addEdgeLine(CCPoint outerPos, CCPoint innerPos, float rot, float glowLen, float glowThick, bool extendLeft, bool extendRight) {
        // Primary outer rim line + inner inset trim line
        spawn(ID_THIN_LINE, outerPos, rot, 1.0f, 1.0f, 4, CH_GLOW);
        if (g_settings.style != DesignStyle::Modern) {
            spawn(ID_THIN_LINE, innerPos, rot, 0.78f, 0.85f, 3, CH_DETAIL);
        }

        // Stretched linear glow along the edge (elongated along line axis, thin across)
        spawn(ID_EDGE_GLOW, outerPos, rot, glowLen, glowThick, 5, CH_GLOW);

        // Optional perpendicular line ticks at open ends for a framed/circuit look
        if (extendLeft && g_settings.style == DesignStyle::Tech) {
            spawn(ID_THIN_LINE, outerPos, rot + 90.0f, 0.32f, 0.75f, 4, CH_GLOW);
        }
        if (extendRight && g_settings.style == DesignStyle::Tech) {
            spawn(ID_THIN_LINE, outerPos, rot - 90.0f, 0.32f, 0.75f, 4, CH_GLOW);
        }
    }

    void addInnerLineCorner(CCPoint pos, float rot, float glowThick) {
        spawn(ID_THIN_LINE, pos, rot, 0.55f, 0.85f, 4, CH_GLOW);
        spawn(ID_EDGE_GLOW, pos, rot, 0.65f, glowThick, 5, CH_GLOW);
    }
};
