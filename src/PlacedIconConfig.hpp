#pragma once
#include <Geode/Geode.hpp>
#include <unordered_map>
using namespace geode::prelude;
static constexpr int ANCHOR_OBJ_ID = 211;
static constexpr int CUSTOM_BTN_ID = 8765;
static constexpr int TOTAL_GD_COLORS = 107;
struct PlacedIconConfig {
    int gamemode = 0;
    int iconID = 1;
    int primaryColor = 0;
    int secondaryColor = 3;
    int glowColor = 3;
    bool hasGlow = false;
    bool isMini = false;
    bool operator==(PlacedIconConfig const&) const = default;
};
template <>
struct matjson::Serialize<PlacedIconConfig> {
    static Result<PlacedIconConfig> fromJson(matjson::Value const& val) {
        PlacedIconConfig cfg;
        cfg.gamemode = val["gamemode"].asInt().unwrapOr(0);
        cfg.iconID = val["iconID"].asInt().unwrapOr(1);
        cfg.primaryColor = val["primaryColor"].asInt().unwrapOr(0);
        cfg.secondaryColor = val["secondaryColor"].asInt().unwrapOr(3);
        cfg.glowColor = val["glowColor"].asInt().unwrapOr(3);
        cfg.hasGlow = val["hasGlow"].asBool().unwrapOr(false);
        cfg.isMini = val["isMini"].asBool().unwrapOr(false);
        return Ok(cfg);
    }
    static matjson::Value toJson(PlacedIconConfig const& cfg) {
        return matjson::makeObject({
            {"gamemode", cfg.gamemode},
            {"iconID", cfg.iconID},
            {"primaryColor", cfg.primaryColor},
            {"secondaryColor", cfg.secondaryColor},
            {"glowColor", cfg.glowColor},
            {"hasGlow", cfg.hasGlow},
            {"isMini", cfg.isMini}
        });
    }
};
using LevelIconMap = std::unordered_map<std::string, PlacedIconConfig>;
static constexpr IconType MODE_TYPES[] = {
    IconType::Cube, IconType::Ship, IconType::Ball, IconType::Ufo,
    IconType::Wave, IconType::Robot, IconType::Spider, IconType::Swing
};
inline int getMaxIconsForMode(int mode) {
    return GameManager::sharedState()->countForType(MODE_TYPES[std::clamp(mode, 0, 7)]);
}
inline std::string getLevelKey(GJGameLevel* level) {
    if (!level) return "icons_temp";
    int id = level->m_levelID.value();
    if (id > 0) return "icons_online_" + std::to_string(id);
    return "icons_local_" + std::string(level->m_levelName);
}
inline std::string getCoordKey(GameObject* obj) {
    int x = static_cast<int>(std::round(obj->getPositionX() * 10.f));
    int y = static_cast<int>(std::round(obj->getPositionY() * 10.f));
    return std::to_string(x) + "_" + std::to_string(y);
}
inline void applyIconStyle(SimplePlayer* player, PlacedIconConfig const& cfg) {
    if (!player) return;
    auto gm = GameManager::sharedState();
    int mode = std::clamp(cfg.gamemode, 0, 7);
    player->m_hasGlowOutline = cfg.hasGlow;
    player->updatePlayerFrame(cfg.iconID, MODE_TYPES[mode]);
    player->setColor(gm->colorForIdx(cfg.primaryColor));
    player->setSecondColor(gm->colorForIdx(cfg.secondaryColor));
    if (cfg.hasGlow) {
        player->enableCustomGlowColor(gm->colorForIdx(cfg.glowColor));
        if (player->m_outlineSprite) player->m_outlineSprite->setVisible(true);
    } else {
        player->disableCustomGlowColor();
        if (player->m_outlineSprite) player->m_outlineSprite->setVisible(false);
    }
    player->updateColors();
}
