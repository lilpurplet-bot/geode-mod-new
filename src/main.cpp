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
    constexpr int CHANNEL_DARK = 1;
    constexpr int CHANNEL_GLOW = 2;

    // Replace IDs with your preferred GD objects
    constexpr int ID_SOLID_BASE   = 211;
    constexpr int ID_EDGE_LINE    = 1753;
    constexpr int ID_GLOW_EDGE    = 1888;
    constexpr int ID_GLOW_CORNER  = 1888;
}

class $modify(AccurateGlowEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto sprite = CCSprite::createWithSpriteFrameName("GJ_paintBtn_001.png");
        if (sprite) {
            sprite->setScale(0.7f);
            auto btn = CCMenuItemSpriteExtra::create(
                sprite,
                this,
                menu_selector(AccurateGlowEditorUI::onAccurateGlow)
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

    void onAccurateGlow(CCObject*) {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("Glow Style", "Select structure blocks first.", "OK")->show();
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

        for (const auto& cell : cells) {
            CCPoint center = {cell.x * GRID_SIZE, cell.y * GRID_SIZE};
            NeighborMap nb = getNeighbors(cell.x, cell.y, occupied);

            // Base dark fill
            if (auto baseObj = m_editorLayer->createObject(ID_SOLID_BASE, center, false)) {
                baseObj->setZOrder(-1);
                if (baseObj->m_baseColor) {
                    baseObj->m_baseColor->m_colorID = CHANNEL_DARK;
                }
            }

            // Cardinal edges and glow
            if (!nb.n) spawnEdge({center.x, center.y + half}, 0.0f);
            if (!nb.s) spawnEdge({center.x, center.y - half}, 180.0f);
            if (!nb.w) spawnEdge({center.x - half, center.y}, 270.0f);
            if (!nb.e) spawnEdge({center.x + half, center.y}, 90.0f);

            // Outer convex corners (two adjacent sides open)
            if (!nb.n && !nb.e) spawnCorner({center.x + half, center.y + half}, 45.0f);
            if (!nb.n && !nb.w) spawnCorner({center.x - half, center.y + half}, 315.0f);
            if (!nb.s && !nb.e) spawnCorner({center.x + half, center.y - half}, 135.0f);
            if (!nb.s && !nb.w) spawnCorner({center.x - half, center.y - half}, 225.0f);

            // Inner concave corners (two adjacent sides filled, diagonal empty)
            if (nb.n && nb.e && !nb.ne) spawnCorner({center.x + half, center.y + half}, 45.0f);
            if (nb.n && nb.w && !nb.nw) spawnCorner({center.x - half, center.y + half}, 315.0f);
            if (nb.s && nb.e && !nb.se) spawnCorner({center.x + half, center.y - half}, 135.0f);
            if (nb.s && nb.w && !nb.sw) spawnCorner({center.x - half, center.y - half}, 225.0f);
        }

        m_editorLayer->updateOptions();
        Notification::create("Applied accurate Glow Style", NotificationIcon::Success)->show();
    }

    void spawnEdge(CCPoint pos, float rot) {
        if (auto lineObj = m_editorLayer->createObject(ID_EDGE_LINE, pos, false)) {
            lineObj->setRotation(rot);
            lineObj->setZOrder(2);
            if (lineObj->m_baseColor) lineObj->m_baseColor->m_colorID = CHANNEL_GLOW;
        }
        if (auto glowObj = m_editorLayer->createObject(ID_GLOW_EDGE, pos, false)) {
            glowObj->setRotation(rot);
            glowObj->setScale(1.1f);
            glowObj->setZOrder(3);
            if (glowObj->m_baseColor) glowObj->m_baseColor->m_colorID = CHANNEL_GLOW;
        }
    }

    void spawnCorner(CCPoint pos, float rot) {
        if (auto cornerGlow = m_editorLayer->createObject(ID_GLOW_CORNER, pos, false)) {
            cornerGlow->setRotation(rot);
            cornerGlow->setScale(0.85f);
            cornerGlow->setZOrder(4);
            if (cornerGlow->m_baseColor) cornerGlow->m_baseColor->m_colorID = CHANNEL_GLOW;
        }
    }
};
