#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <typeinfo>

using namespace geode::prelude;

static int g_capturedCustomFilterID = 0;
static bool g_forceSelectFilterActive = false;

static std::set<GameObject*> g_tracedOutCameras;
static std::set<GameObject*> g_tracedInObjects;
static std::map<int, bool> s_knownGameplayIDs;

static bool isActualTriggerID(int id) {
    return id != 31;
}

static bool isSpecialGameplayBlock(int id) {
    // Letras D (1755), J (1813), S (1829), H (1859), F (2866)
    return id == 1755 || id == 1813 || id == 1829 || id == 1859 || id == 2866;
}

static bool isMonsterHazardID(int id) {
    // Mantem apenas os IDs exclusivos de monstros reais que matam;
    // itens Type 7 (1586, 1588, 1590-1593, 1889-1892, 3646-3659) ficam livres para serem apagados como Deco,
    // enquanto monstros animados reais continuam protegidos pelo Type 47 (AnimatedHazard) ou Type 2 (Hazard).
    if (id == 918 || id == 1327 || id == 1328 ||
        id == 1584 || id == 1587 || id == 1589 || id == 1594 ||
        (id >= 1732 && id <= 1736) ||
        (id >= 2012 && id <= 2014)) {
        return true;
    }
    return false;
}

static bool isShaderTrigger(int id) {
    // 2925 e Camera Mode (protegido); 3663 e Percent (protegido)
    if (id == 2925 || id == 3663) return false;

    if (id >= 2904 && id <= 2928) {
        return true;
    }
    if (id >= 3664 && id <= 3666) {
        return true;
    }
    return false;
}

static bool isRealGradientObject(GameObject* obj) {
    if (!obj) return false;
    if (obj->m_objectID == 2903) return true;
    if (obj->m_objectID == 3662) {
        // ID 3662 e compartilhado entre Gradient e Link Visible; verifica a classe real para proteger Link Visible
        std::string clsName = typeid(*obj).name();
        return clsName.find("Gradient") != std::string::npos;
    }
    return false;
}

static bool isCounterLabelObject(int id) {
    return id == 1615;
}

static bool isKeyframePointObject(int id) {
    return id == 3032;
}

static bool isPhysicalAreaTrigger(int id) {
    // Area Move (3006), Area Rotate (3007), Area Scale (3008) e suas versoes Edit Area (3011, 3012, 3013)
    return id == 3006 || id == 3007 || id == 3008 ||
           id == 3011 || id == 3012 || id == 3013;
}

static bool isAlwaysDeletedVisualTrigger(int id) {
    switch (id) {
        // Efeitos visuais antigos e de entrada
        case 22: case 23: case 24: case 25: case 26: case 27: case 28:
        case 56: case 57: case 58: case 59: case 1915:
        // Color triggers (atual 899 e antigos separados: BG 29, GRND 30, Line 104, Obj 105, 3DL 744, GRND2 900, Line 915)
        case 29: case 30: case 104: case 105: case 744: case 899: case 900: case 915:
        // Pulse (1006) e Alpha (1007)
        case 1006: case 1007:
        // Area Fade/Tint e Enter Fade/Tint
        case 3009: case 3010: case 3014: case 3015:
        case 3020: case 3021:
        // Shake, BG/GR/MG Change, Hide/Show Player
        case 1520:
        case 1818: case 1819:
        case 3029: case 3030: case 3031:
        case 1612: case 1613:
            return true;
        default:
            return false;
    }
}

static bool isCollectibleOrPixelItemID(int id) {
    // Protege moeda (1329), chave (1275) e todos os coletaveis pixelados ate o Save (4539)
    if (id == 1329 || id == 1275 || (id >= 3675 && id <= 4539)) {
        return true;
    }
    return false;
}

static bool isGameplayObject(GameObject* obj) {
    if (!obj) return true;

    int id = obj->m_objectID;

    // 1. Sempre protege StartPos (31), Portal de Teleporte Laranja (2064), Pads especiais (2069/3645),
    // Player Control (1932), Percent (3663), letras D/J/S/H/F, triggers fisicos de Area e monstros que matam
    if (id == 31 || id == 2064 || id == 2069 || id == 3645 || id == 1932 || id == 3663 ||
        isSpecialGameplayBlock(id) || isMonsterHazardID(id) || isPhysicalAreaTrigger(id)) {
        return true;
    }

    // 2. Triggers visuais sempre sao considerados Deco
    if (isAlwaysDeletedVisualTrigger(id)) return false;

    // 3. Triggers opcionais conforme configuracao do usuario
    if (isShaderTrigger(id)) {
        return !Mod::get()->getSettingValue<bool>("remove-shaders");
    }
    if (isRealGradientObject(obj)) {
        return !Mod::get()->getSettingValue<bool>("remove-gradient");
    }
    if (isCounterLabelObject(id)) {
        return !Mod::get()->getSettingValue<bool>("remove-counter");
    }
    if (isKeyframePointObject(id)) {
        return !Mod::get()->getSettingValue<bool>("remove-keyframe");
    }

    // 4. Protege Type 40 (Pads especiais da 2.2) e Type 47 (AnimatedHazard / monstros que matam)
    int objType = static_cast<int>(obj->m_objectType);
    if (objType == 40 || objType == 47) return true;

    // 5. Demais objetos nativos de gameplay e triggers essenciais
    switch (obj->m_objectType) {
        case GameObjectType::Solid:
        case GameObjectType::Hazard:
        case GameObjectType::InverseGravityPortal:
        case GameObjectType::NormalGravityPortal:
        case GameObjectType::ShipPortal:
        case GameObjectType::CubePortal:
        case GameObjectType::YellowJumpPad:
        case GameObjectType::PinkJumpPad:
        case GameObjectType::GravityPad:
        case GameObjectType::YellowJumpRing:
        case GameObjectType::PinkJumpRing:
        case GameObjectType::GravityRing:
        case GameObjectType::InverseMirrorPortal:
        case GameObjectType::NormalMirrorPortal:
        case GameObjectType::BallPortal:
        case GameObjectType::RegularSizePortal:
        case GameObjectType::MiniSizePortal:
        case GameObjectType::UfoPortal:
        case GameObjectType::Modifier:
        case GameObjectType::Breakable:
        case GameObjectType::SecretCoin:
        case GameObjectType::DualPortal:
        case GameObjectType::SoloPortal:
        case GameObjectType::Slope:
        case GameObjectType::WavePortal:
        case GameObjectType::RobotPortal:
        case GameObjectType::TeleportPortal:
        case GameObjectType::GreenRing:
        case GameObjectType::Collectible:
        case GameObjectType::UserCoin:
        case GameObjectType::DropRing:
        case GameObjectType::SpiderPortal:
        case GameObjectType::RedJumpPad:
        case GameObjectType::RedJumpRing:
        case GameObjectType::CustomRing:
        case GameObjectType::DashRing:
        case GameObjectType::GravityDashRing:
        case GameObjectType::CollisionObject:
        case GameObjectType::SwingPortal:
        case GameObjectType::GravityTogglePortal:
        case GameObjectType::SpiderOrb:
        case GameObjectType::SpiderPad:
        case GameObjectType::TeleportOrb:
            return true;
        default:
            break;
    }

    return false;
}

static void learnObjectTypeIfClean(GameObject* obj) {
    if (!obj || obj->m_isNoTouch) return;
    s_knownGameplayIDs[obj->m_objectID] = isGameplayObject(obj);
}

static bool isKnownSolidOrSlopeID(int id) {
    if ((id >= 1 && id <= 7) || (id >= 82 && id <= 84) || id == 40 || id == 41 || id == 42 ||
        (id >= 62 && id <= 68) || (id >= 69 && id <= 78) || (id >= 90 && id <= 98) ||
        (id >= 155 && id <= 159) || (id >= 180 && id <= 188) || (id >= 191 && id <= 199) ||
        (id >= 247 && id <= 254) || (id >= 280 && id <= 285) || (id >= 467 && id <= 472) ||
        (id >= 641 && id <= 659) || (id >= 675 && id <= 680) || (id >= 717 && id <= 736) ||
        (id >= 904 && id <= 914) || (id >= 1190 && id <= 1226) || (id >= 1330 && id <= 1345) ||
        (id >= 1619 && id <= 1650) || (id >= 1715 && id <= 1731) || (id >= 1964 && id <= 2011) ||
        (id >= 3034 && id <= 3599) || isCollectibleOrPixelItemID(id) || isMonsterHazardID(id) ||
        id == 2064 || id == 2069 || id == 3645) {
        return true;
    }
    return false;
}

static bool isStructuralNoTouchBlock(GameObject* obj) {
    if (!obj || !obj->m_isNoTouch) return false;

    auto it = s_knownGameplayIDs.find(obj->m_objectID);
    if (it != s_knownGameplayIDs.end()) {
        return it->second;
    }

    return isKnownSolidOrSlopeID(obj->m_objectID);
}

static bool isLayoutOrGameplayItem(GameObject* obj, bool preserveNoTouch) {
    if (!obj) return true;
    if (preserveNoTouch && isStructuralNoTouchBlock(obj)) return true;
    return isGameplayObject(obj);
}

static std::string getTriggerFriendlyName(int id) {
    switch (id) {
        case 29:   return "Color (BG)";
        case 30:   return "Color (Ground)";
        case 104:  return "Color (Line Old)";
        case 105:  return "Color (Obj)";
        case 744:  return "Color (3DL)";
        case 899:  return "Color";
        case 900:  return "Color (Ground 2)";
        case 901:  return "Move";
        case 915:  return "Color (Line)";
        case 1006: return "Pulse";
        case 1007: return "Alpha";
        case 1049: return "Toggle";
        case 1268: return "Spawn";
        case 1346: return "Rotate";
        case 1347: return "Follow";
        case 1520: return "Shake";
        case 1585: return "Animate";
        case 1595: return "Touch";
        case 1611: return "Count";
        case 1612: return "Hide Player";
        case 1613: return "Show Player";
        case 1616: return "Stop";
        case 1811: return "Instant Count";
        case 1814: return "Follow Player Y";
        case 1815: return "Collision";
        case 1817: return "Pickup";
        case 1912: return "Random";
        case 1913: return "Zoom Camera";
        case 1914: return "Static Camera";
        case 1916: return "Offset Camera";
        case 1932: return "Player Control";
        case 1934: return "Song";
        case 1935: return "TimeWarp";
        case 2015: return "Rotate Gameplay";
        case 2062: return "Edge Camera";
        case 2067: return "Scale";
        case 2068: return "Adv. Random";
        case 2899: return "Options";
        case 2900: return "Enable Trail";
        case 2901: return "Disable Trail";
        case 2903: return "Gradient";
        case 2904: return "Shader";
        case 2905: return "Shock Wave";
        case 2907: return "Shock Line";
        case 2909: return "Glitch";
        case 2910: return "Chromatic";
        case 2911: return "Chromatic Glitch";
        case 2912: return "Pixelate";
        case 2913: return "Lens Circle";
        case 2914: return "Radial Blur";
        case 2915: return "Motion Blur";
        case 2916: return "Bulge";
        case 2917: return "Pinch";
        case 2919: return "Gray Scale";
        case 2920: return "Sepia";
        case 2921: return "Invert Color";
        case 2922: return "Hue";
        case 2923: return "Edit Color";
        case 2924: return "Split Screen";
        case 2925: return "Camera Mode";
        case 2999: return "Setup MG";
        case 3006: return "Area Move";
        case 3007: return "Area Rotate";
        case 3008: return "Area Scale";
        case 3009: return "Area Fade";
        case 3010: return "Area Tint";
        case 3011: return "Edit Area Move";
        case 3012: return "Edit Area Rotate";
        case 3013: return "Edit Area Scale";
        case 3014: return "Edit Area Fade";
        case 3015: return "Edit Area Tint";
        case 3016: return "Adv. Follow";
        case 3017: return "Edit Adv. Follow";
        case 3018: return "Re-Target Adv. Follow";
        case 3020: return "Enter Fade";
        case 3021: return "Enter Tint";
        case 3022: return "Teleport";
        case 3024: return "Keyframe";
        case 3029: return "Change BG";
        case 3030: return "Change GR";
        case 3031: return "Change MG";
        case 3033: return "Keyframe Anim";
        case 3600: return "End";
        case 3602: return "SFX";
        case 3603: return "Event Link";
        case 3604: return "UI Settings";
        case 3605: return "Visibility Link";
        case 3606: return "BG Color";
        case 3607: return "Sequence";
        case 3608: return "Spawn Particle";
        case 3609: return "Instant Collision";
        case 3612: return "MG Color";
        case 3613: return "Persistent Item";
        case 3614: return "Timer";
        case 3615: return "Timer Event";
        case 3617: return "Timer Control";
        case 3618: return "Reset";
        case 3619: return "Item Edit";
        case 3620: return "Item Compare";
        case 3641: return "State Block";
        case 3642: return "Force Block";
        case 3660: return "Player Control";
        case 3661: return "Link Visible";
        case 3662: return "Gradient / Link Vis";
        case 3663: return "Percent";
        default:   return "Trigger ID " + std::to_string(id);
    }
}

static bool objectHasGroup(GameObject* obj, int groupID) {
    if (!obj || groupID <= 0 || !obj->m_groups) return false;
    for (int i = 0; i < 10; ++i) {
        if (obj->m_groups->at(i) == groupID) return true;
    }
    return false;
}

static int getStaticCameraTargetGroup(GameObject* obj) {
    if (!obj || obj->m_objectID != 1914) return 0;
    if (auto eff = typeinfo_cast<EffectGameObject*>(obj)) {
        if (eff->m_targetGroupID > 0) return eff->m_targetGroupID;
        if (eff->m_centerGroupID > 0) return eff->m_centerGroupID;
    }
    return 0;
}

static CCMenuItemToggler* findTogglerByIDs(CCNode* root, std::initializer_list<const char*> ids) {
    if (!root) return nullptr;
    for (const char* id : ids) {
        if (auto node = root->getChildByIDRecursive(id)) {
            if (auto toggler = typeinfo_cast<CCMenuItemToggler*>(node)) {
                return toggler;
            }
        }
    }
    return nullptr;
}

static CCMenuItem* findMenuItemExactUpper(CCNode* node, const std::string& exactUpper) {
    if (!node) return nullptr;
    if (auto lbl = typeinfo_cast<CCLabelBMFont*>(node)) {
        std::string str = lbl->getString();
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);
        if (str == exactUpper) {
            CCNode* p = lbl->getParent();
            for (int i = 0; i < 6 && p; ++i) {
                if (auto item = typeinfo_cast<CCMenuItem*>(p)) {
                    return item;
                }
                p = p->getParent();
            }
        }
    }
    if (auto children = node->getChildren()) {
        for (auto* child : CCArrayExt<CCNode*>(children)) {
            if (auto found = findMenuItemExactUpper(child, exactUpper)) {
                return found;
            }
        }
    }
    return nullptr;
}

static void syncIndividualTracesIfOpen() {
    auto scene = CCDirector::sharedDirector()->getRunningScene();
    if (!scene) return;
    auto groupLayer = scene->getChildByType<SetGroupIDLayer>(0);
    if (!groupLayer) return;

    auto ui = EditorUI::get();
    if (!ui) return;
    auto selected = ui->getSelectedObjects();
    if (!selected || selected->count() == 0) return;

    auto tOut = findTogglerByIDs(groupLayer, {"trace-out-toggle", "trace-out-toggler", "trace-out"});
    auto tIn = findTogglerByIDs(groupLayer, {"trace-in-toggle", "trace-in-toggler", "trace-in"});

    if ((!tOut || !tIn) && groupLayer->m_buttonMenu) {
        std::vector<CCMenuItemToggler*> rightToggles;
        for (auto* node : CCArrayExt<CCNode*>(groupLayer->m_buttonMenu->getChildren())) {
            if (auto toggler = typeinfo_cast<CCMenuItemToggler*>(node)) {
                if (toggler->getPositionX() > 140.0f) {
                    rightToggles.push_back(toggler);
                }
            }
        }
        std::sort(rightToggles.begin(), rightToggles.end(), [](auto* a, auto* b) {
            return a->getPositionY() > b->getPositionY();
        });
        if (rightToggles.size() >= 4) {
            if (!tOut) tOut = rightToggles[2];
            if (!tIn) tIn = rightToggles[3];
        }
    }

    for (auto* obj : CCArrayExt<GameObject*>(selected)) {
        if (!obj) continue;

        if (tOut && obj->m_objectID == 1914) {
            if (tOut->isToggled()) {
                g_tracedOutCameras.insert(obj);
            } else {
                g_tracedOutCameras.erase(obj);
            }
        }

        if (tIn) {
            if (tIn->isToggled()) {
                g_tracedInObjects.insert(obj);
            } else {
                g_tracedInObjects.erase(obj);
            }
        }
    }
}

class TriggerInfoPopup : public geode::Popup {
protected:
    bool init() {
        if (!Popup::init(330.0f, 245.0f)) return false;

        this->setTitle("Trigger & Group Info");

        auto lel = LevelEditorLayer::get();
        if (!lel || !lel->m_objects) return true;

        int totalTriggers = 0;
        std::map<std::string, int> triggerCounts;
        std::map<int, int> allLevelGroupCounts;

        for (auto* obj : CCArrayExt<GameObject*>(lel->m_objects)) {
            if (!obj) continue;

            int objType = static_cast<int>(obj->m_objectType);
            if ((obj->m_objectType == GameObjectType::Modifier || objType == 45) && isActualTriggerID(obj->m_objectID)) {
                totalTriggers++;
                triggerCounts[getTriggerFriendlyName(obj->m_objectID)]++;
            }

            if (obj->m_groups) {
                for (int i = 0; i < 10; ++i) {
                    int gid = obj->m_groups->at(i);
                    if (gid > 0) {
                        allLevelGroupCounts[gid]++;
                    }
                }
            }
        }

        auto layerSize = m_mainLayer->getContentSize();

        std::string summaryText = "Triggers: " + std::to_string(totalTriggers) +
                                  "  |  Groups: " + std::to_string(allLevelGroupCounts.size());
        auto summaryLbl = CCLabelBMFont::create(summaryText.c_str(), "goldFont.fnt");
        summaryLbl->setScale(0.46f);
        summaryLbl->setPosition({layerSize.width * 0.5f, layerSize.height - 44.0f});
        m_mainLayer->addChild(summaryLbl);

        std::vector<std::string> lines;

        if (Mod::get()->getSettingValue<bool>("show-object-debug")) {
            if (auto ui = EditorUI::get()) {
                if (auto sel = ui->getSelectedObjects()) {
                    if (sel->count() >= 1) {
                        if (auto firstObj = typeinfo_cast<GameObject*>(sel->objectAtIndex(0))) {
                            lines.push_back("[Objeto Selecionado]");
                            lines.push_back("ID: " + std::to_string(firstObj->m_objectID) +
                                            "  |  Type: " + std::to_string(static_cast<int>(firstObj->m_objectType)));
                            lines.push_back("------------------------------");
                        }
                    }
                }
            }
        }

        if (allLevelGroupCounts.empty()) {
            lines.push_back("Nenhum Group ID usado no level.");
        } else {
            lines.push_back("[Groups no Level]");
            for (auto const& [gid, count] : allLevelGroupCounts) {
                lines.push_back("Group " + std::to_string(gid) + ": " + std::to_string(count) + " objeto(s)");
            }
        }

        lines.push_back("------------------------------");

        if (triggerCounts.empty()) {
            lines.push_back("Nenhum trigger encontrado.");
        } else {
            lines.push_back("[Detalhamento por Trigger]");
            std::vector<std::pair<std::string, int>> sorted(triggerCounts.begin(), triggerCounts.end());
            std::sort(sorted.begin(), sorted.end(), [](auto const& a, auto const& b) {
                return a.second > b.second;
            });
            for (auto const& [name, count] : sorted) {
                lines.push_back(name + ": " + std::to_string(count));
            }
        }

        float scrollW = 290.0f;
        float scrollH = 165.0f;

        auto bg = CCScale9Sprite::create("square02b_001.png");
        bg->setColor({0, 0, 0});
        bg->setOpacity(90);
        bg->setContentSize({scrollW, scrollH});
        bg->setPosition({layerSize.width * 0.5f, layerSize.height * 0.5f - 18.0f});
        m_mainLayer->addChild(bg);

        auto scroll = ScrollLayer::create({scrollW, scrollH});
        scroll->setAnchorPoint({0.5f, 0.5f});
        scroll->ignoreAnchorPointForPosition(false);
        scroll->setPosition({layerSize.width * 0.5f, layerSize.height * 0.5f - 18.0f});

        float lineHeight = 18.0f;
        float contentH = std::max(scrollH, static_cast<float>(lines.size()) * lineHeight + 14.0f);
        scroll->m_contentLayer->setContentSize({scrollW, contentH});

        for (size_t i = 0; i < lines.size(); ++i) {
            auto lbl = CCLabelBMFont::create(lines[i].c_str(), "bigFont.fnt");
            lbl->setScale(0.40f);
            lbl->setAnchorPoint({0.5f, 0.5f});
            float y = contentH - 14.0f - static_cast<float>(i) * lineHeight;
            lbl->setPosition({scrollW * 0.5f, y});

            if (!lines[i].empty() && lines[i][0] == '[') lbl->setColor({100, 220, 255});
            scroll->m_contentLayer->addChild(lbl);
        }

        scroll->moveToTop();
        m_mainLayer->addChild(scroll);

        return true;
    }

public:
    static TriggerInfoPopup* create() {
        auto ret = new TriggerInfoPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(CreatorHelperEditorUI, EditorUI) {
    struct Fields {
        CCMenu* m_topMenu = nullptr;
        CCMenu* m_sideMenu = nullptr;
        CCMenuItemSpriteExtra* m_previewBtn = nullptr;
        CCMenuItemSpriteExtra* m_filterBtn = nullptr;
        CCMenuItemSpriteExtra* m_triggerInfoBtn = nullptr;
        CCMenuItemSpriteExtra* m_cleanDecoBtn = nullptr;
        bool m_isFilteringSelection = false;
    };

    void updatePreviewButtonVisual(bool checked = false) {
        if (!m_fields->m_previewBtn) return;
        auto newSpr = CCSprite::createWithSpriteFrameName(checked ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png");
        newSpr->setScale(0.65f);
        m_fields->m_previewBtn->setNormalImage(newSpr);
    }

    void refreshPreviewCheckboxFromSelection() {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            updatePreviewButtonVisual(false);
            return;
        }

        GameObject* targetObj = selected->count() == 1 ? typeinfo_cast<GameObject*>(selected->objectAtIndex(0)) : nullptr;
        CCArray* targetArr = selected->count() > 1 ? selected : nullptr;

        if (auto groupLayer = SetGroupIDLayer::create(targetObj, targetArr)) {
            if (auto prevToggle = findTogglerByIDs(groupLayer, {"preview-toggle", "preview-toggler", "preview"})) {
                updatePreviewButtonVisual(prevToggle->isToggled());
                return;
            }
        }
        updatePreviewButtonVisual(false);
    }

    void updateFilterButtonVisual() {
        if (!m_fields->m_filterBtn) return;
        if (auto spr = typeinfo_cast<ButtonSprite*>(m_fields->m_filterBtn->getNormalImage())) {
            spr->updateBGImage(g_forceSelectFilterActive ? "GJ_button_01.png" : "GJ_button_04.png");
        }
    }

    void onToggleSelectFilter(CCObject*) {
        g_forceSelectFilterActive = !g_forceSelectFilterActive;
        if (g_forceSelectFilterActive) {
            if (auto sel = this->getSelectedObjects()) {
                if (sel->count() > 0) {
                    if (auto first = typeinfo_cast<GameObject*>(sel->objectAtIndex(0))) {
                        g_capturedCustomFilterID = first->m_objectID;
                    }
                }
            }
        }
        updateFilterButtonVisual();
        Notification::create(
            g_forceSelectFilterActive ? "Select Filter: ON" : "Select Filter: OFF",
            NotificationIcon::Info,
            0.8f
        )->show();
    }

    void onToggleNativePreview(CCObject*) {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            Notification::create("Selecione um portal/objeto primeiro!", NotificationIcon::Warning, 1.0f)->show();
            return;
        }

        GameObject* targetObj = selected->count() == 1 ? typeinfo_cast<GameObject*>(selected->objectAtIndex(0)) : nullptr;
        CCArray* targetArr = selected->count() > 1 ? selected : nullptr;

        auto groupLayer = SetGroupIDLayer::create(targetObj, targetArr);
        if (!groupLayer) return;

        auto nativePreviewToggle = findTogglerByIDs(groupLayer, {"preview-toggle", "preview-toggler", "preview"});
        if (!nativePreviewToggle) {
            Notification::create("Este objeto nao tem Preview!", NotificationIcon::Warning, 1.0f)->show();
            return;
        }

        bool newState = !nativePreviewToggle->isToggled();
        nativePreviewToggle->activate();

        if (m_editorLayer) {
            m_editorLayer->m_previewMode = true;
            m_editorLayer->updatePreviewParticles();
        }

        updatePreviewButtonVisual(newState);
        Notification::create(
            newState ? "Preview: ON" : "Preview: OFF",
            NotificationIcon::Info,
            0.8f
        )->show();
    }

    void onShowTriggerInfo(CCObject*) {
        if (auto popup = TriggerInfoPopup::create()) {
            popup->show();
        }
    }

    void onSelectAllDeco(CCObject*) {
        if (!m_editorLayer || !m_editorLayer->m_objects) return;

        bool preserveNoTouch = Mod::get()->getSettingValue<bool>("preserve-notouch");
        for (auto* obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
            learnObjectTypeIfClean(obj);
        }

        auto decoObjs = CCArray::create();
        for (auto* obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
            if (!obj) continue;
            if (!isLayoutOrGameplayItem(obj, preserveNoTouch)) {
                decoObjs->addObject(obj);
            }
        }

        if (decoObjs->count() == 0) {
            Notification::create("Nenhuma Deco encontrada!", NotificationIcon::Info, 1.0f)->show();
            return;
        }

        m_fields->m_isFilteringSelection = true;
        this->deselectAll();
        this->selectObjects(decoObjs, true);
        m_fields->m_isFilteringSelection = false;

        this->updateButtons();
        Notification::create(
            "Selecionados " + std::to_string(decoObjs->count()) + " objetos de Deco!",
            NotificationIcon::Success,
            1.0f
        )->show();
    }

    void onSelectAllLayout(CCObject*) {
        if (!m_editorLayer || !m_editorLayer->m_objects) return;

        bool preserveNoTouch = Mod::get()->getSettingValue<bool>("preserve-notouch");
        for (auto* obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
            learnObjectTypeIfClean(obj);
        }

        auto layoutObjs = CCArray::create();
        for (auto* obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
            if (!obj) continue;
            if (isLayoutOrGameplayItem(obj, preserveNoTouch)) {
                layoutObjs->addObject(obj);
            }
        }

        if (layoutObjs->count() == 0) {
            Notification::create("Nenhum objeto de layout encontrado!", NotificationIcon::Info, 1.0f)->show();
            return;
        }

        m_fields->m_isFilteringSelection = true;
        this->deselectAll();
        this->selectObjects(layoutObjs, true);
        m_fields->m_isFilteringSelection = false;

        this->updateButtons();
        Notification::create(
            "Selecionados " + std::to_string(layoutObjs->count()) + " objetos de layout!",
            NotificationIcon::Success,
            1.0f
        )->show();
    }

    void injectSelectButtonsInDropdown(CCNode* root) {
        if (!root) return;
        if (root->getChildByIDRecursive("select-all-deco-dropdown-btn"_spr)) return;

        CCMenuItem* selectAllItem = findMenuItemExactUpper(root, "SELECT ALL");
        if (!selectAllItem) return;

        auto menu = typeinfo_cast<CCMenu*>(selectAllItem->getParent());
        if (!menu) return;

        float btnX = selectAllItem->getPositionX();
        float selAllY = selectAllItem->getPositionY();

        float nativeScale = 1.0f;
        float nativeW = 180.0f;
        float nativeH = 30.0f;
        if (auto itemExtra = typeinfo_cast<CCMenuItemSpriteExtra*>(selectAllItem)) {
            if (auto norm = itemExtra->getNormalImage()) {
                nativeScale = norm->getScale();
                nativeW = norm->getContentSize().width;
                nativeH = norm->getContentSize().height;
            }
        }

        std::vector<CCMenuItem*> verticalItems;
        for (auto* child : CCArrayExt<CCNode*>(menu->getChildren())) {
            if (auto item = typeinfo_cast<CCMenuItem*>(child)) {
                if (std::abs(item->getPositionX() - btnX) < 12.0f) {
                    verticalItems.push_back(item);
                }
            }
        }
        if (verticalItems.size() < 2) return;

        std::sort(verticalItems.begin(), verticalItems.end(), [](auto* a, auto* b) {
            return a->getPositionY() > b->getPositionY();
        });

        float stepY = std::abs(verticalItems[0]->getPositionY() - verticalItems[1]->getPositionY());
        if (stepY < 10.0f) stepY = 27.0f;

        for (auto* item : verticalItems) {
            if (item->getPositionY() < selAllY - 1.0f) {
                item->setPositionY(item->getPositionY() - stepY * 2.0f);
            }
        }

        auto makeDropdownBtn = [&](const char* text, const char* id, SEL_MenuHandler selector, float posY) {
            int btnWidth = std::max(140, static_cast<int>(nativeW - 20.0f));
            float btnHeight = (nativeH > 10.0f) ? nativeH : 30.0f;
            auto spr = ButtonSprite::create(text, btnWidth, true, "bigFont.fnt", "GJ_button_04.png", btnHeight, 0.50f);
            spr->setScale(nativeScale);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, selector);
            btn->setID(id);
            btn->setPosition({btnX, posY});
            menu->addChild(btn);
        };

        makeDropdownBtn(
            "SELECT ALL DECO",
            "select-all-deco-dropdown-btn"_spr,
            menu_selector(CreatorHelperEditorUI::onSelectAllDeco),
            selAllY - stepY
        );

        makeDropdownBtn(
            "SELECT ALL LAYOUT",
            "select-all-layout-dropdown-btn"_spr,
            menu_selector(CreatorHelperEditorUI::onSelectAllLayout),
            selAllY - stepY * 2.0f
        );

        // Aumenta a area de rolagem com folga extra para os ultimos botoes (Uncheck Portals / Select All High Detail)
        CCNode* p = menu->getParent();
        for (int depth = 0; depth < 6 && p; ++depth) {
            if (auto scroll = typeinfo_cast<ScrollLayer*>(p)) {
                float extraScroll = stepY * 2.6f + 16.0f;
                auto cSize = scroll->m_contentLayer->getContentSize();
                scroll->m_contentLayer->setContentSize({cSize.width, cSize.height + extraScroll});
                for (auto* child : CCArrayExt<CCNode*>(scroll->m_contentLayer->getChildren())) {
                    child->setPositionY(child->getPositionY() + extraScroll);
                }
                scroll->moveToTop();
                break;
            }
            p = p->getParent();
        }
    }

    void onCleanDecoConfirm(CCObject*) {
        if (!m_editorLayer || !m_editorLayer->m_objects) return;

        bool preserveNoTouch = Mod::get()->getSettingValue<bool>("preserve-notouch");

        for (auto* obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
            learnObjectTypeIfClean(obj);
        }

        int count = 0;
        for (auto* obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
            if (!obj) continue;
            if (isLayoutOrGameplayItem(obj, preserveNoTouch)) continue;
            count++;
        }

        if (count == 0) {
            Notification::create("Nenhuma decoracao encontrada!", NotificationIcon::Info, 1.2f)->show();
            return;
        }

        std::string objWord = (count == 1) ? "objeto" : "objetos";
        std::string keepText = preserveNoTouch
            ? "(O layout e os blocos NoTouch serao mantidos)"
            : "(Apenas a decoracao sera removida)";

        std::string msg = "Deseja apagar <cy>" + std::to_string(count) + "</c> " + objWord + " de decoracao?\n" + keepText;

        geode::createQuickPopup(
            "Limpar Decoracao",
            msg,
            "Cancelar", "Apagar",
            [this, preserveNoTouch](auto*, bool btn2) {
                if (!btn2) return;
                if (!m_editorLayer || !m_editorLayer->m_objects) return;

                auto targets = CCArray::create();
                for (auto* obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
                    if (!obj) continue;
                    if (isLayoutOrGameplayItem(obj, preserveNoTouch)) continue;
                    targets->addObject(obj);
                }

                unsigned int totalRemoved = targets->count();
                if (totalRemoved == 0) return;

                m_fields->m_isFilteringSelection = true;
                this->deselectAll();
                this->selectObjects(targets, true);
                if (m_trashBtn) {
                    m_trashBtn->activate();
                }
                m_fields->m_isFilteringSelection = false;

                if (m_editorLayer->m_undoObjects) {
                    m_editorLayer->m_undoObjects->removeAllObjects();
                }
                if (m_editorLayer->m_redoObjects) {
                    m_editorLayer->m_redoObjects->removeAllObjects();
                }

                this->updateButtons();
                std::string removedWord = (totalRemoved == 1) ? "objeto removido!" : "objetos removidos!";
                Notification::create(
                    std::to_string(totalRemoved) + " " + removedWord,
                    NotificationIcon::Success,
                    1.2f
                )->show();
            }
        );
    }

    CCArray* filterObjectsArray(CCArray* objs) {
        if (!objs || objs->count() == 0) return objs;
        if (!Mod::get()->getSettingValue<bool>("enabled") ||
            !Mod::get()->getSettingValue<bool>("fix-select-filter")) {
            return objs;
        }

        auto gm = GameManager::sharedState();
        int filterMode = gm->getIntGameVariable("0004");
        bool customFilterActive = g_forceSelectFilterActive || gm->getGameVariable("0068") || (filterMode == 2);
        bool staticFilterActive = gm->getGameVariable("0064") || (filterMode == 1);

        int filterObjectID = gm->getIntGameVariable("0005");
        if ((g_forceSelectFilterActive || filterObjectID <= 0) && g_capturedCustomFilterID > 0) {
            filterObjectID = g_capturedCustomFilterID;
        }

        bool filterObjEnabled = (customFilterActive || staticFilterActive) && (filterObjectID > 0);

        bool filterGrpEnabled = gm->getGameVariable("0065");
        int filterGroupID = gm->getIntGameVariable("0006");

        bool filterColEnabled = gm->getGameVariable("0066");
        int filterColorID = gm->getIntGameVariable("0007");

        if (!filterObjEnabled && (!filterGrpEnabled || filterGroupID <= 0) && (!filterColEnabled || filterColorID <= 0)) {
            return objs;
        }

        auto filtered = CCArray::create();
        for (auto* obj : CCArrayExt<GameObject*>(objs)) {
            if (!obj) continue;

            if (filterObjEnabled && obj->m_objectID != filterObjectID) continue;
            if (filterGrpEnabled && filterGroupID > 0 && !objectHasGroup(obj, filterGroupID)) continue;
            if (filterColEnabled && filterColorID > 0) {
                int baseCol = obj->m_baseColor ? obj->m_baseColor->m_colorID : 0;
                int detailCol = obj->m_detailColor ? obj->m_detailColor->m_colorID : 0;
                if (baseCol != filterColorID && detailCol != filterColorID) continue;
            }
            filtered->addObject(obj);
        }
        return filtered;
    }

    $override
    bool init(LevelEditorLayer* editorLayer) {
        g_capturedCustomFilterID = 0;
        g_forceSelectFilterActive = false;
        g_tracedOutCameras.clear();
        g_tracedInObjects.clear();
        if (!EditorUI::init(editorLayer)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto topMenu = CCMenu::create();
        topMenu->setPosition({0, 0});
        topMenu->setID("creator-helper-top-menu"_spr);
        this->addChild(topMenu, 100);
        m_fields->m_topMenu = topMenu;

        auto infoSpr = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
        infoSpr->setScale(0.85f);
        auto infoBtn = CCMenuItemSpriteExtra::create(
            infoSpr, this, menu_selector(CreatorHelperEditorUI::onShowTriggerInfo)
        );
        infoBtn->setPosition({winSize.width - 186.0f, winSize.height - 22.0f});
        infoBtn->setID("trigger-info-btn"_spr);
        topMenu->addChild(infoBtn);
        m_fields->m_triggerInfoBtn = infoBtn;

        auto sideMenu = CCMenu::create();
        sideMenu->setPosition({0, 0});
        sideMenu->setID("creator-helper-side-menu"_spr);
        this->addChild(sideMenu, 100);
        m_fields->m_sideMenu = sideMenu;

        float colX = winSize.width - 134.0f;

        auto previewLabel = CCLabelBMFont::create("PREVIEW", "goldFont.fnt");
        previewLabel->setScale(0.28f);
        previewLabel->setPosition({colX, winSize.height - 96.0f});
        previewLabel->setID("portal-preview-label"_spr);
        sideMenu->addChild(previewLabel);

        auto checkSpr = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        checkSpr->setScale(0.65f);
        auto previewBtn = CCMenuItemSpriteExtra::create(
            checkSpr, this, menu_selector(CreatorHelperEditorUI::onToggleNativePreview)
        );
        previewBtn->setPosition({colX + 4.0f, winSize.height - 109.0f});
        previewBtn->setID("portal-preview-btn"_spr);
        sideMenu->addChild(previewBtn);
        m_fields->m_previewBtn = previewBtn;
        updatePreviewButtonVisual(false);

        auto filterSpr = ButtonSprite::create("FLT", 22, true, "bigFont.fnt", "GJ_button_04.png", 20.0f, 0.30f);
        auto filterBtn = CCMenuItemSpriteExtra::create(
            filterSpr, this, menu_selector(CreatorHelperEditorUI::onToggleSelectFilter)
        );
        filterBtn->setPosition({colX, winSize.height - 139.0f});
        filterBtn->setID("select-filter-btn"_spr);
        sideMenu->addChild(filterBtn);
        m_fields->m_filterBtn = filterBtn;
        updateFilterButtonVisual();

        if (m_deleteMenu) {
            auto cleanSpr = ButtonSprite::create("CLEAN\nDECO", 24, true, "bigFont.fnt", "GJ_button_06.png", 24.0f, 0.22f);
            cleanSpr->setScale(0.78f);
            auto cleanBtn = CCMenuItemSpriteExtra::create(
                cleanSpr, this, menu_selector(CreatorHelperEditorUI::onCleanDecoConfirm)
            );
            cleanBtn->setID("clean-deco-btn"_spr);

            CCPoint targetPos = {23.0f, -66.0f};
            if (auto delStartPos = m_deleteMenu->getChildByID("delete-all-startpos-btn")) {
                targetPos.y = delStartPos->getPositionY();
            }
            if (auto layoutModeBtn = m_deleteMenu->getChildByIDRecursive("raydeeux.layoutmodeforeditor/layout-mode-btn")) {
                targetPos.x = layoutModeBtn->getPositionX();
            } else {
                float maxX = -9999.0f;
                float minY = 9999.0f;
                for (auto* child : CCArrayExt<CCNode*>(m_deleteMenu->getChildren())) {
                    if (!child) continue;
                    if (child->getPositionX() > maxX) maxX = child->getPositionX();
                    if (child->getPositionY() < minY) minY = child->getPositionY();
                }
                if (maxX > -9000.0f) targetPos.x = maxX;
                if (minY < 9000.0f) targetPos.y = minY;
            }

            cleanBtn->setPosition(targetPos);
            m_deleteMenu->addChild(cleanBtn);
            m_fields->m_cleanDecoBtn = cleanBtn;
        }

        return true;
    }

    $override
    void selectObject(GameObject* obj, bool ignoreFilters) {
        if (obj) {
            g_capturedCustomFilterID = obj->m_objectID;
            learnObjectTypeIfClean(obj);
        }
        EditorUI::selectObject(obj, ignoreFilters);
        this->refreshPreviewCheckboxFromSelection();
    }

    $override
    void deselectAll() {
        EditorUI::deselectAll();
        this->updatePreviewButtonVisual(false);
    }

    $override
    void selectObjects(CCArray* objs, bool ignoreFilters) {
        if (m_fields->m_isFilteringSelection || !objs || objs->count() <= 1) {
            EditorUI::selectObjects(objs, ignoreFilters);
            return;
        }

        m_fields->m_isFilteringSelection = true;
        auto filtered = this->filterObjectsArray(objs);
        EditorUI::selectObjects(filtered, ignoreFilters);
        m_fields->m_isFilteringSelection = false;
    }

    $override
    void selectAll() {
        EditorUI::selectAll();
        if (auto sel = this->getSelectedObjects()) {
            if (sel->count() > 1) {
                auto filtered = this->filterObjectsArray(sel);
                if (filtered->count() != sel->count()) {
                    m_fields->m_isFilteringSelection = true;
                    this->deselectAll();
                    if (filtered->count() > 0) this->selectObjects(filtered, true);
                    m_fields->m_isFilteringSelection = false;
                }
            }
        }
    }

    $override
    void selectAllWithDirection(bool left) {
        EditorUI::selectAllWithDirection(left);
        if (auto sel = this->getSelectedObjects()) {
            if (sel->count() > 1) {
                auto filtered = this->filterObjectsArray(sel);
                if (filtered->count() != sel->count()) {
                    m_fields->m_isFilteringSelection = true;
                    this->deselectAll();
                    if (filtered->count() > 0) this->selectObjects(filtered, true);
                    m_fields->m_isFilteringSelection = false;
                }
            }
        }
    }
};

class $modify(CreatorHelperEditorLayer, LevelEditorLayer) {
    struct Fields {
        CCDrawNode* m_helperDraw = nullptr;
    };

    $override
    void removeObject(GameObject* obj, bool noUndo) {
        if (obj) {
            g_tracedOutCameras.erase(obj);
            g_tracedInObjects.erase(obj);
        }
        LevelEditorLayer::removeObject(obj, noUndo);
    }

    $override
    void updateVisibility(float dt) {
        LevelEditorLayer::updateVisibility(dt);

        syncIndividualTracesIfOpen();

        if (auto scene = CCDirector::sharedDirector()->getRunningScene()) {
            if (auto ui = static_cast<CreatorHelperEditorUI*>(m_editorUI)) {
                ui->injectSelectButtonsInDropdown(scene);
            }
        }

        bool isTesting = (m_playbackMode != PlaybackMode::Not);

        if (m_editorUI) {
            if (auto topMenu = m_editorUI->getChildByID("creator-helper-top-menu"_spr)) {
                topMenu->setVisible(!isTesting);
            }
            if (auto sideMenu = m_editorUI->getChildByID("creator-helper-side-menu"_spr)) {
                sideMenu->setVisible(!isTesting);
            }
        }

        if (!m_fields->m_helperDraw) {
            m_fields->m_helperDraw = CCDrawNode::create();
            if (m_objectLayer) {
                m_objectLayer->addChild(m_fields->m_helperDraw, 9999);
            } else {
                this->addChild(m_fields->m_helperDraw, 9999);
            }
        }

        auto drawNode = m_fields->m_helperDraw;
        drawNode->clear();

        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        if (!Mod::get()->getSettingValue<bool>("static-camera-trace") || !m_objects) return;

        ccColor4F traceCol = ccc4f(0.0f, 1.0f, 0.45f, 0.9f);

        if (!g_tracedOutCameras.empty()) {
            for (auto* cam : g_tracedOutCameras) {
                if (!cam || !cam->getParent() || cam->m_objectID != 1914) continue;
                int camTargetGID = getStaticCameraTargetGroup(cam);
                if (camTargetGID <= 0) continue;

                CCPoint startPos = cam->getPosition();
                for (auto* target : CCArrayExt<GameObject*>(m_objects)) {
                    if (!target || target == cam) continue;
                    if (objectHasGroup(target, camTargetGID)) {
                        CCPoint endPos = target->getPosition();
                        drawNode->drawSegment(startPos, endPos, 1.2f, traceCol);
                        drawNode->drawDot(endPos, 3.5f, traceCol);
                    }
                }
            }
        }

        if (!g_tracedInObjects.empty()) {
            for (auto* obj : g_tracedInObjects) {
                if (!obj || !obj->getParent() || !obj->m_groups) continue;

                std::vector<int> objGroups;
                for (int i = 0; i < 10; ++i) {
                    int gid = obj->m_groups->at(i);
                    if (gid > 0) objGroups.push_back(gid);
                }
                if (objGroups.empty()) continue;

                CCPoint objPos = obj->getPosition();
                for (auto* other : CCArrayExt<GameObject*>(m_objects)) {
                    if (!other || other == obj || other->m_objectID != 1914) continue;
                    int camTargetGID = getStaticCameraTargetGroup(other);
                    if (camTargetGID > 0 && std::find(objGroups.begin(), objGroups.end(), camTargetGID) != objGroups.end()) {
                        CCPoint camPos = other->getPosition();
                        drawNode->drawSegment(objPos, camPos, 1.2f, traceCol);
                        drawNode->drawDot(camPos, 3.5f, traceCol);
                    }
                }
            }
        }
    }
};
