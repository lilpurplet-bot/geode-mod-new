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
        Circuit = 0, // Stepped circuit traces + crisp rim (Image 2 & 3)
        Faceted = 1, // Angled/diagonal geometric lines + rim (Image 1 & 3)
        NeonRim = 2  // Clean dark fill + strong linear edge glow (Image 1 & 3)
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
        DesignStyle style   = DesignStyle::Circuit;
        ccColor3B baseColor   = {10, 8, 22};
        ccColor3B detailColor = {48, 16, 44};
        ccColor3B glowColor   = {60, 215, 245};
        bool glowBlending     = true;
    };

    StyleSettings g_settings;

    constexpr float GRID_SIZE = 30.0f;

    // Color channels (901, 902, 903) — updated directly without spawning color triggers
    constexpr int CH_BASE   = 901;
    constexpr int CH_DETAIL = 902;
    constexpr int CH_GLOW   = 903;

    // GD object IDs: solid block/spike fills, thin lines, and linear edge glow
    constexpr int ID_SOLID_BLOCK = 211;
    constexpr int ID_SPIKE       = 8;
    constexpr int ID_THIN_LINE   = 1753;
    constexpr int ID_EDGE_GLOW   = 1888;

    const char* styleName(DesignStyle s) {
        switch (s) {
            case DesignStyle::Faceted: return "Faceted";
            case DesignStyle::NeonRim: return "Neon Rim";
            default:                   return "Circuit";
        }
    }

    bool isSpikeObject(GameObject* obj) {
        if (!obj) return false;
        int id = obj->m_objectID;
        return id == 8 || id == 39 || id == 103 || id == 243 || id == 1715 || id == 1716;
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
        CCSize boxSize = {410.f, 310.f};

        m_mainLayer->removeAllChildren();

        // Single clean dark popup card (no overlapping inset sprite)
        auto bg = CCScale9Sprite::create("GJ_square01.png");
        bg->setContentSize(boxSize);
        bg->setPosition(winSize / 2);
        bg->setColor({24, 26, 38});
        m_mainLayer->addChild(bg);

        float left = winSize.width / 2 - boxSize.width / 2;
        float right = winSize.width / 2 + boxSize.width / 2;
        float top = winSize.height / 2 + boxSize.height / 2;
        float bottom = winSize.height / 2 - boxSize.height / 2;
        float centerX = winSize.width / 2;

        // 1. Header band
        auto title = CCLabelBMFont::create("GLOW LINE BUILDER", "goldFont.fnt");
        title->setScale(0.68f);
        title->setPosition({centerX, top - 20.f});
        m_mainLayer->addChild(title);

        auto subTitle = CCLabelBMFont::create("CHANNELS 901 / 902 / 903  •  LINE GLOW + SPIKES", "bigFont.fnt");
        subTitle->setScale(0.27f);
        subTitle->setColor({135, 160, 195});
        subTitle->setPosition({centerX, top - 36.f});
        m_mainLayer->addChild(subTitle);

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);

        auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        closeSpr->setScale(0.68f);
        auto closeBtn = CCMenuItemSpriteExtra::create(closeSpr, this, menu_selector(GlowStylePopup::onCloseBtn));
        closeBtn->setPosition({right - 12.f, top - 12.f});
        menu->addChild(closeBtn);

        // 2. Style selector row (left side) & 6 compact presets (right side)
        float rowTopY = top - 66.f;

        auto styleHdr = CCLabelBMFont::create("STYLE", "bigFont.fnt");
        styleHdr->setScale(0.35f);
        styleHdr->setColor({155, 175, 205});
        styleHdr->setAnchorPoint({0.f, 0.5f});
        styleHdr->setPosition({left + 24.f, rowTopY + 12.f});
        m_mainLayer->addChild(styleHdr);

        auto prevSpr = ButtonSprite::create("<", 22, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.4f);
        auto prevBtn = CCMenuItemSpriteExtra::create(prevSpr, this, menu_selector(GlowStylePopup::onPrevStyle));
        prevBtn->setPosition({left + 40.f, rowTopY - 12.f});
        menu->addChild(prevBtn);

        m_styleLabel = CCLabelBMFont::create(styleName(g_settings.style), "bigFont.fnt");
        m_styleLabel->setScale(0.4f);
        m_styleLabel->setColor({95, 225, 255});
        m_styleLabel->setPosition({left + 100.f, rowTopY - 12.f});
        m_mainLayer->addChild(m_styleLabel);

        auto nextSpr = ButtonSprite::create(">", 22, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.4f);
        auto nextBtn = CCMenuItemSpriteExtra::create(nextSpr, this, menu_selector(GlowStylePopup::onNextStyle));
        nextBtn->setPosition({left + 160.f, rowTopY - 12.f});
        menu->addChild(nextBtn);

        const std::vector<Preset> presets = {
            {"Cyber",   {8, 12, 26},  {18, 56, 92},  {55, 215, 245}},
            {"Synth",   {16, 6, 28},  {64, 18, 96},  {210, 80, 235}},
            {"Ember",   {22, 8, 4},   {88, 22, 34},  {240, 165, 65}},
            {"Crimson", {22, 6, 10},  {84, 14, 28},  {235, 75, 105}},
            {"Jade",    {6, 20, 14},  {14, 72, 48},  {70, 225, 150}},
            {"Nocturne",{10, 12, 18}, {36, 42, 62},  {170, 190, 225}}
        };

        for (size_t i = 0; i < presets.size(); ++i) {
            const auto& p = presets[i];
            auto spr = ButtonSprite::create(p.name, 54, true, "bigFont.fnt", "GJ_button_04.png", 20.f, 0.35f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GlowStylePopup::onPreset));
            btn->setTag(static_cast<int>(i));
            float col = static_cast<float>(i % 3) - 1.0f;
            float row = static_cast<float>(i / 3);
            btn->setPosition({right - 102.f + col * 64.f, rowTopY + 6.f - row * 26.f});
            menu->addChild(btn);
        }

        // 3. Channel rows (well below presets, well above bottom bar)
        addColorRow("901 BASE",   &g_settings.baseColor,   left, top - 134.f, m_baseSwatch,   menu, 100);
        addColorRow("902 DETAIL", &g_settings.detailColor, left, top - 166.f, m_detailSwatch, menu, 200);
        addColorRow("903 GLOW",   &g_settings.glowColor,   left, top - 198.f, m_glowSwatch,   menu, 300);

        // 4. Bottom action bar
        float botY = bottom + 28.f;
        m_blendToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(GlowStylePopup::onToggleBlend), 0.65f
        );
        m_blendToggle->toggle(g_settings.glowBlending);
        m_blendToggle->setPosition({left + 40.f, botY});
        menu->addChild(m_blendToggle);

        auto blendLbl = CCLabelBMFont::create("ADDITIVE GLOW", "bigFont.fnt");
        blendLbl->setScale(0.35f);
        blendLbl->setColor({190, 205, 225});
        blendLbl->setAnchorPoint({0.f, 0.5f});
        blendLbl->setPosition({left + 60.f, botY});
        m_mainLayer->addChild(blendLbl);

        auto applySpr = ButtonSprite::create("APPLY STYLE", "bigFont.fnt", "GJ_button_01.png", 0.7f);
        auto applyBtn = CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(GlowStylePopup::onConfirm));
        applyBtn->setPosition({right - 92.f, botY});
        menu->addChild(applyBtn);

        refreshUI();
        return true;
    }

    bool setup() {
        return true;
    }

    void addColorRow(const char* label, ccColor3B* target, float ox, float y, CCLayerColor*& swatchOut, CCMenu* menu, int tagBase) {
        auto lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setScale(0.36f);
        lbl->setColor({215, 225, 240});
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({ox + 24.f, y});
        m_mainLayer->addChild(lbl);

        auto swatchFrame = CCLayerColor::create({100, 115, 145, 255}, 28.f, 20.f);
        swatchFrame->setPosition({ox + 148.f, y - 10.f});
        m_mainLayer->addChild(swatchFrame);

        swatchOut = CCLayerColor::create({target->r, target->g, target->b, 255}, 24.f, 16.f);
        swatchOut->setPosition({ox + 150.f, y - 8.f});
        m_mainLayer->addChild(swatchOut);

        const char* chNames[3] = {"R+", "G+", "B+"};
        for (int c = 0; c < 3; ++c) {
            auto spr = ButtonSprite::create(chNames[c], 28, true, "bigFont.fnt", "GJ_button_05.png", 20.f, 0.36f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GlowStylePopup::onStepChannel));
            btn->setTag(tagBase + c);
            btn->setPosition({ox + 214.f + c * 48.f, y});
            menu->addChild(btn);
        }
    }

    void onPrevStyle(CCObject*) {
        int cur = static_cast<int>(g_settings.style);
        g_settings.style = static_cast<DesignStyle>((cur + 2) % 3);
        refreshUI();
    }

    void onNextStyle(CCObject*) {
        int cur = static_cast<int>(g_settings.style);
        g_settings.style = static_cast<DesignStyle>((cur + 1) % 3);
        refreshUI();
    }

    void onPreset(CCObject* sender) {
        switch (sender->getTag()) {
            case 0: g_settings.baseColor = {8, 12, 26};  g_settings.detailColor = {18, 56, 92};  g_settings.glowColor = {55, 215, 245}; break;
            case 1: g_settings.baseColor = {16, 6, 28};  g_settings.detailColor = {64, 18, 96};  g_settings.glowColor = {210, 80, 235}; break;
            case 2: g_settings.baseColor = {22, 8, 4};   g_settings.detailColor = {88, 22, 34};  g_settings.glowColor = {240, 165, 65}; break;
            case 3: g_settings.baseColor = {22, 6, 10};  g_settings.detailColor = {84, 14, 28};  g_settings.glowColor = {235, 75, 105}; break;
            case 4: g_settings.baseColor = {6, 20, 14};  g_settings.detailColor = {14, 72, 48};  g_settings.glowColor = {70, 225, 150}; break;
            case 5: g_settings.baseColor = {10, 12, 18}; g_settings.detailColor = {36, 42, 62};  g_settings.glowColor = {170, 190, 225}; break;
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
            FLAlertLayer::create("Glow Style", "Select blocks or spikes first.", "OK")->show();
            return;
        }

        GlowStylePopup::create([this]() {
            this->buildStyledBlockDesign();
        })->show();
    }

    // Styles a spike so its body/fill uses dark base/detail (901/902) and its slopes have crisp glowing rim/line glow (903)
    void decorateSpike(CCPoint pos, float rot, float scale) {
        auto* spike = spawn(ID_SPIKE, pos, rot, scale, scale, 2, CH_BASE);
        if (!spike) return;

        // Angled line highlights & linear edge glow along the two flanks of the spike
        float rad = CC_DEGREES_TO_RADIANS(rot);
        float dirX = std::sin(rad);
        float dirY = std::cos(rad);
        float perpX = std::cos(rad);
        float perpY = -std::sin(rad);

        float halfH = 10.f * scale;
        float halfW = 6.5f * scale;

        CCPoint leftMid  = {pos.x - perpX * halfW + dirX * (halfH * 0.2f), pos.y - perpY * halfW + dirY * (halfH * 0.2f)};
        CCPoint rightMid = {pos.x + perpX * halfW + dirX * (halfH * 0.2f), pos.y + perpY * halfW + dirY * (halfH * 0.2f)};
        CCPoint baseLine = {pos.x - dirX * (halfH * 0.75f), pos.y - dirY * (halfH * 0.75f)};

        spawn(ID_THIN_LINE, leftMid,  rot + 28.f,  0.55f * scale, 0.85f, 4, CH_GLOW);
        spawn(ID_THIN_LINE, rightMid, rot - 28.f,  0.55f * scale, 0.85f, 4, CH_GLOW);
        spawn(ID_THIN_LINE, baseLine, rot + 90.f,  0.48f * scale, 0.80f, 4, CH_DETAIL);

        spawn(ID_EDGE_GLOW, leftMid,  rot + 28.f,  0.65f * scale, 0.26f, 5, CH_GLOW);
        spawn(ID_EDGE_GLOW, rightMid, rot - 28.f,  0.65f * scale, 0.26f, 5, CH_GLOW);
    }

    void buildStyledBlockDesign() {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) return;

        applyChannelsToLevel();

        std::unordered_set<GridCoord, GridCoordHash> occupied;
        std::vector<GridCoord> blockCells;
        std::vector<GameObject*> selectedSpikes;

        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            if (!obj) continue;
            if (isSpikeObject(obj)) {
                selectedSpikes.push_back(obj);
                continue;
            }
            CCPoint pos = obj->getPosition();
            int gx = static_cast<int>(std::round(pos.x / GRID_SIZE));
            int gy = static_cast<int>(std::round(pos.y / GRID_SIZE));
            if (occupied.insert({gx, gy}).second) {
                blockCells.push_back({gx, gy});
            }
        }

        const float half = GRID_SIZE * 0.5f;

        for (const auto& cell : blockCells) {
            CCPoint c = {cell.x * GRID_SIZE, cell.y * GRID_SIZE};
            NeighborMap nb = getNeighbors(cell.x, cell.y, occupied);
            bool checker = ((cell.x + cell.y) & 1) == 0;

            // Dark base fill (901) + recessed detail fill (902)
            spawn(ID_SOLID_BLOCK, c, 0.0f, 1.0f, 1.0f, -5, CH_BASE);
            spawn(ID_SOLID_BLOCK, c, 0.0f, 0.86f, 0.86f, -3, CH_DETAIL);

            // Interior geometric design matching the 3 reference screenshots
            if (g_settings.style == DesignStyle::Circuit) {
                // Stepped circuit bars & corner L-brackets inside the dark block
                spawn(checker ? ID_TECH_BLOCK_A : ID_TECH_BLOCK_B, c, checker ? 0.0f : 90.0f, 0.72f, 0.72f, -2, CH_DETAIL);
                spawn(ID_THIN_LINE, {c.x - 5.f, c.y + 6.f}, 0.0f,  0.45f, 0.75f, 2, CH_GLOW);
                spawn(ID_THIN_LINE, {c.x - 9.f, c.y + 3.f}, 90.0f, 0.25f, 0.75f, 2, CH_GLOW);
                spawn(ID_THIN_LINE, {c.x + 5.f, c.y - 6.f}, 0.0f,  0.45f, 0.75f, 2, CH_DETAIL);
                spawn(ID_THIN_LINE, {c.x + 9.f, c.y - 3.f}, 90.0f, 0.25f, 0.75f, 2, CH_DETAIL);
            } else if (g_settings.style == DesignStyle::Faceted) {
                // Angled/diagonal structural struts & crisp line cuts
                spawn(checker ? ID_TECH_BLOCK_A : ID_TECH_BLOCK_B, c, checker ? 0.0f : 90.0f, 0.76f, 0.76f, -2, CH_DETAIL);
                spawn(ID_THIN_LINE, c, 45.0f,  0.88f, 0.85f, 2, CH_GLOW);
                spawn(ID_THIN_LINE, c, -45.0f, 0.65f, 0.80f, 2, CH_DETAIL);
            } else {
                // NeonRim: dark recessed core with clean directional line bars
                spawn(ID_THIN_LINE, {c.x, c.y + 5.f}, 0.0f,  0.65f, 0.75f, 2, CH_GLOW);
                spawn(ID_THIN_LINE, {c.x, c.y - 5.f}, 0.0f,  0.65f, 0.75f, 2, CH_DETAIL);
                spawn(ID_EDGE_GLOW, c, checker ? 0.0f : 90.0f, 1.15f, 0.28f, 3, CH_GLOW);
            }

            float glowLen   = (g_settings.style == DesignStyle::NeonRim) ? 1.25f : 1.0f;
            float glowThick = (g_settings.style == DesignStyle::NeonRim) ? 0.34f : 0.22f;

            // Exposed edges: crisp glowing rim line + inset detail line + linear edge glow + spikes on platform surface
            if (!nb.n) {
                addEdgeLine({c.x, c.y + half}, {c.x, c.y + half - 5.5f}, 0.0f, glowLen, glowThick, !nb.w, !nb.e);
                if (g_settings.style == DesignStyle::Circuit && !nb.e) {
                    // Stepped circuit lead extending off top-right platform edge (like Image 2)
                    spawn(ID_THIN_LINE, {c.x + half + 4.5f, c.y + half}, 90.0f, 0.36f, 0.75f, 3, CH_GLOW);
                }
                if (g_settings.style == DesignStyle::Faceted) {
                    decorateSpike({c.x, c.y + half + 9.f}, 0.0f, 0.75f);
                }
            }
            if (!nb.s) {
                addEdgeLine({c.x, c.y - half}, {c.x, c.y - half + 5.5f}, 180.0f, glowLen, glowThick, !nb.e, !nb.w);
                if (g_settings.style == DesignStyle::Faceted) {
                    decorateSpike({c.x, c.y - half - 9.f}, 180.0f, 0.75f);
                }
            }
            if (!nb.w) {
                addEdgeLine({c.x - half, c.y}, {c.x - half + 5.5f, c.y}, 270.0f, glowLen, glowThick, !nb.s, !nb.n);
            }
            if (!nb.e) {
                addEdgeLine({c.x + half, c.y}, {c.x + half - 5.5f, c.y}, 90.0f, glowLen, glowThick, !nb.n, !nb.s);
            }

            // Inner concave corners: sharp line turn (no round glow)
            if (nb.n && nb.e && !nb.ne) addInnerLineCorner({c.x + half, c.y + half}, 45.0f,  glowThick);
            if (nb.n && nb.w && !nb.nw) addInnerLineCorner({c.x - half, c.y + half}, 315.0f, glowThick);
            if (nb.s && nb.e && !nb.se) addInnerLineCorner({c.x + half, c.y - half}, 135.0f, glowThick);
            if (nb.s && nb.w && !nb.sw) addInnerLineCorner({c.x - half, c.y - half}, 225.0f, glowThick);
        }

        // Decorate any spikes that were directly selected
        for (auto* spikeObj : selectedSpikes) {
            float sc = spikeObj->getScaleX() > 0.f ? spikeObj->getScaleX() : 1.0f;
            decorateSpike(spikeObj->getPosition(), spikeObj->getRotation(), sc);
        }

        m_editorLayer->updateOptions();
        Notification::create(
            fmt::format("Applied {} Style (Ch 901-903)", styleName(g_settings.style)),
            NotificationIcon::Success
        )->show();
    }

    void addEdgeLine(CCPoint outerPos, CCPoint innerPos, float rot, float glowLen, float glowThick, bool capLeft, bool capRight) {
        spawn(ID_THIN_LINE, outerPos, rot, 1.0f, 1.0f, 4, CH_GLOW);
        if (g_settings.style != DesignStyle::NeonRim) {
            spawn(ID_THIN_LINE, innerPos, rot, 0.80f, 0.85f, 3, CH_DETAIL);
        }
        spawn(ID_EDGE_GLOW, outerPos, rot, glowLen, glowThick, 5, CH_GLOW);

        if (g_settings.style == DesignStyle::Circuit) {
            if (capLeft)  spawn(ID_THIN_LINE, outerPos, rot + 90.0f, 0.30f, 0.75f, 4, CH_GLOW);
            if (capRight) spawn(ID_THIN_LINE, outerPos, rot - 90.0f, 0.30f, 0.75f, 4, CH_GLOW);
        }
    }

    void addInnerLineCorner(CCPoint pos, float rot, float glowThick) {
        spawn(ID_THIN_LINE, pos, rot, 0.55f, 0.85f, 4, CH_GLOW);
        spawn(ID_EDGE_GLOW, pos, rot, 0.65f, glowThick, 5, CH_GLOW);
    }
};
