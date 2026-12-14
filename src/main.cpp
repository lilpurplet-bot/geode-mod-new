#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <cmath>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

namespace {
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

    constexpr float GRID_SIZE = 30.0f;

    // Color channels:
    // Channel 1: Dark base fill (set to dark shade of your theme)
    // Channel 2: Mid-tone inner block design (set to main theme color)
    // Channel 3: Bright highlight / glow (enable Blending on Channel 3 in GD!)
    constexpr int COLOR_BASE      = 1;
    constexpr int COLOR_MID_DESIGN = 2;
    constexpr int COLOR_GLOW      = 3;

    // Standard GD Glow-Style block design object IDs
    constexpr int ID_DARK_BASE      = 211;   // Solid dark base block
    constexpr int ID_INNER_PLATE    = 506;   // Inner structural block detail
    constexpr int ID_INNER_CORE     = 915;   // Center geometric detail piece
    constexpr int ID_OUTLINE_LINE   = 1753;  // Crisp edge outline / bevel line
    constexpr int ID_EDGE_GLOW      = 1888;  // Directional edge glow strip
    constexpr int ID_CORNER_GLOW    = 1887;  // Radial corner glow
}

class $modify(GlowDesignEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto sprite = CCSprite::createWithSpriteFrameName("GJ_paintBtn_001.png");
        if (sprite) {
            sprite->setScale(0.7f);
            auto btn = CCMenuItemSpriteExtra::create(
                sprite,
                this,
                menu_selector(GlowDesignEditorUI::onApplyGlowDesign)
            );
            if (auto menu = this->getChildByID("editor-buttons-menu")) {
                menu->addChild(btn);
                menu->updateLayout();
            }
        }

        return true;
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
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = colorID;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = colorID;
        return obj;
    }

    void onApplyGlowDesign(CCObject*) {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("Glow Style", "Select blocks first.", "OK")->show();
            return;
        }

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
        const float inset = GRID_SIZE * 0.28f;

        for (const auto& cell : cells) {
            CCPoint c = {cell.x * GRID_SIZE, cell.y * GRID_SIZE};
            NeighborMap nb = getNeighbors(cell.x, cell.y, occupied);

            // Layer 1: Dark base block
            spawn(ID_DARK_BASE, c, 0.0f, 1.0f, -2, COLOR_BASE);

            // Layer 2: Inner structural block design (alternating pattern by grid coords)
            float coreRot = ((cell.x + cell.y) % 2 == 0) ? 0.0f : 45.0f;
            spawn(ID_INNER_PLATE, c, 0.0f, 0.72f, 0, COLOR_MID_DESIGN);
            spawn(ID_INNER_CORE, c, coreRot, 0.48f, 1, COLOR_GLOW);

            // Layer 3: Exposed edges (outer crisp line + inner bevel + tight edge glow)
            if (!nb.n) addEdge({c.x, c.y + half}, {c.x, c.y + inset}, 0.0f);
            if (!nb.s) addEdge({c.x, c.y - half}, {c.x, c.y - inset}, 180.0f);
            if (!nb.w) addEdge({c.x - half, c.y}, {c.x - inset, c.y}, 270.0f);
            if (!nb.e) addEdge({c.x + half, c.y}, {c.x + inset, c.y}, 90.0f);

            // Layer 4: Outer corners (bright corner accent + tight corner glow)
            if (!nb.n && !nb.e) addCorner({c.x + half, c.y + half}, 45.0f, 0.55f);
            if (!nb.n && !nb.w) addCorner({c.x - half, c.y + half}, 315.0f, 0.55f);
            if (!nb.s && !nb.e) addCorner({c.x + half, c.y - half}, 135.0f, 0.55f);
            if (!nb.s && !nb.w) addCorner({c.x - half, c.y - half}, 225.0f, 0.55f);

            // Layer 5: Inner concave corners
            if (nb.n && nb.e && !nb.ne) addCorner({c.x + half, c.y + half}, 45.0f, 0.45f);
            if (nb.n && nb.w && !nb.nw) addCorner({c.x - half, c.y + half}, 315.0f, 0.45f);
            if (nb.s && nb.e && !nb.se) addCorner({c.x + half, c.y - half}, 135.0f, 0.45f);
            if (nb.s && nb.w && !nb.sw) addCorner({c.x - half, c.y - half}, 225.0f, 0.45f);
        }

        m_editorLayer->updateOptions();
        Notification::create("Applied Glow Style block design", NotificationIcon::Success)->show();
    }

    void addEdge(CCPoint outerPos, CCPoint innerPos, float rot) {
        // Outer bright outline
        spawn(ID_OUTLINE_LINE, outerPos, rot, 1.0f, 3, COLOR_GLOW);
        // Inner secondary bevel line for block depth
        spawn(ID_OUTLINE_LINE, innerPos, rot, 0.65f, 2, COLOR_MID_DESIGN);
        // Tight directional edge glow (scaled down so it hugs the edge instead of flooding the screen)
        spawn(ID_EDGE_GLOW, outerPos, rot, 0.55f, 4, COLOR_GLOW);
    }

    void addCorner(CCPoint pos, float rot, float glowScale) {
        spawn(ID_INNER_CORE, pos, rot, 0.32f, 5, COLOR_GLOW);
        spawn(ID_CORNER_GLOW, pos, rot, glowScale, 6, COLOR_GLOW);
    }
};
