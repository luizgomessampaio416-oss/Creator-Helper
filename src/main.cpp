#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

static bool g_previewToggleActive = true;

static bool isBoundedGamemodePortal(int id, float& outHeight) {
    // Alturas aproximadas das bordas de teto/chao dos modos limitados no GD (em unidades de bloco)
    switch (id) {
        case 13:   // Ship Portal
        case 47:   // Ball Portal
        case 111:  // UFO Portal
        case 660:  // Spider Portal
        case 1933: // Swing Portal
            outHeight = 300.0f; // 10 blocos de altura
            return true;
        case 1331: // Wave Portal
            outHeight = 300.0f;
            return true;
        default:
            return false;
    }
}

static std::string getTriggerFriendlyName(int id) {
    switch (id) {
        case 901:  return "Move";
        case 1007: return "Alpha";
        case 1006: return "Pulse";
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
        case 1932: return "Enter Effect";
        case 1934: return "Song";
        case 1935: return "TimeWarp";
        case 2015: return "Rotate Gameplay";
        case 2062: return "Edge Camera";
        case 2067: return "Scale";
        case 2068: return "Adv. Random";
        case 2899: return "Options";
        case 2900: return "Enable Trail";
        case 2901: return "Disable Trail";
        case 2903: return "BG Speed";
        case 2904: return "MG Speed";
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
        case 2923: return "Edit Song";
        case 2924: return "Edit SFX";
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
        case 3662: return "Gradient";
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

class $modify(CreatorHelperEditorUI, EditorUI) {
    struct Fields {
        CCMenuItemSpriteExtra* m_previewBtn = nullptr;
        CCMenuItemSpriteExtra* m_triggerInfoBtn = nullptr;
    };

    void updatePreviewButtonVisual() {
        if (!m_fields->m_previewBtn) return;
        if (auto spr = typeinfo_cast<ButtonSprite*>(m_fields->m_previewBtn->getNormalImage())) {
            spr->updateBGImage(g_previewToggleActive ? "GJ_button_01.png" : "GJ_button_04.png");
        }
    }

    void onToggleObjectPreview(CCObject*) {
        g_previewToggleActive = !g_previewToggleActive;
        updatePreviewButtonVisual();
        Notification::create(
            g_previewToggleActive ? "Portal Preview: ON" : "Portal Preview: OFF",
            NotificationIcon::Info,
            0.8f
        )->show();
    }

    void onShowTriggerInfo(CCObject*) {
        auto lel = LevelEditorLayer::get();
        if (!lel || !lel->m_objects) return;

        int totalTriggers = 0;
        std::map<std::string, int> triggerCounts;

        for (auto* obj : CCArrayExt<GameObject*>(lel->m_objects)) {
            if (!obj) continue;
            if (obj->m_objectType == GameObjectType::Modifier) {
                totalTriggers++;
                triggerCounts[getTriggerFriendlyName(obj->m_objectID)]++;
            }
        }

        // Verifica se ha objetos selecionados com Group ID ou Target Group ID
        std::map<int, int> groupObjectCounts;
        auto selected = this->getSelectedObjects();
        if (selected) {
            for (auto* obj : CCArrayExt<GameObject*>(selected)) {
                if (!obj) continue;
                if (obj->m_groups) {
                    for (int i = 0; i < 10; ++i) {
                        int gid = obj->m_groups->at(i);
                        if (gid > 0) groupObjectCounts[gid] = 0;
                    }
                }
                if (auto eff = typeinfo_cast<EffectGameObject*>(obj)) {
                    if (eff->m_targetGroupID > 0) {
                        groupObjectCounts[eff->m_targetGroupID] = 0;
                    }
                }
            }
        }

        if (!groupObjectCounts.empty()) {
            for (auto* obj : CCArrayExt<GameObject*>(lel->m_objects)) {
                if (!obj) continue;
                for (auto& [gid, count] : groupObjectCounts) {
                    if (objectHasGroup(obj, gid)) {
                        count++;
                    }
                }
            }
        }

        std::string infoText = "<cy>Total de Triggers no Level:</c> <cg>" + std::to_string(totalTriggers) + "</c>\n\n";

        if (!groupObjectCounts.empty()) {
            infoText += "<cp>Objetos nos Groups Selecionados:</c>\n";
            for (auto const& [gid, count] : groupObjectCounts) {
                infoText += "Group <cy>" + std::to_string(gid) + "</c>: <cg>" + std::to_string(count) + "</c> objeto(s)\n";
            }
            infoText += "\n";
        }

        if (triggerCounts.empty()) {
            infoText += "Nenhum trigger encontrado neste level.";
        } else {
            infoText += "<cl>Detalhamento por Tipo:</c>\n";
            std::vector<std::pair<std::string, int>> sorted(triggerCounts.begin(), triggerCounts.end());
            std::sort(sorted.begin(), sorted.end(), [](auto const& a, auto const& b) {
                return a.second > b.second;
            });

            int shown = 0;
            for (auto const& [name, count] : sorted) {
                infoText += name + ": <cy>" + std::to_string(count) + "</c>\n";
                if (++shown >= 18) {
                    if (sorted.size() > 18) {
                        infoText += "... e mais " + std::to_string(sorted.size() - 18) + " tipos.";
                    }
                    break;
                }
            }
        }

        FLAlertLayer::create("Trigger & Group Info", infoText, "OK")->show();
    }

    $override
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        // 1. Botao de Trigger Info no topo (proximo ao BPM)
        auto infoMenu = CCMenu::create();
        infoMenu->setPosition({0, 0});
        infoMenu->setID("creator-helper-top-menu"_spr);
        this->addChild(infoMenu, 100);

        auto infoSpr = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
        infoSpr->setScale(0.85f);
        auto infoBtn = CCMenuItemSpriteExtra::create(
            infoSpr, this, menu_selector(CreatorHelperEditorUI::onShowTriggerInfo)
        );
        // Posicionado a esquerda do botao BPM no topo direito
        infoBtn->setPosition({winSize.width - 178.0f, winSize.height - 24.0f});
        infoBtn->setID("trigger-info-btn"_spr);
        infoMenu->addChild(infoBtn);
        m_fields->m_triggerInfoBtn = infoBtn;

        // 2. Botao de Object Preview na barra lateral direita (abaixo de Copy Values / Replace Selected)
        auto previewSpr = ButtonSprite::create("PREV", 26, true, "bigFont.fnt", "GJ_button_01.png", 26.0f, 0.35f);
        auto previewBtn = CCMenuItemSpriteExtra::create(
            previewSpr, this, menu_selector(CreatorHelperEditorUI::onToggleObjectPreview)
        );
        previewBtn->setPosition({winSize.width - 144.0f, winSize.height - 152.0f});
        previewBtn->setID("portal-preview-btn"_spr);
        infoMenu->addChild(previewBtn);
        m_fields->m_previewBtn = previewBtn;
        updatePreviewButtonVisual();

        return true;
    }

    $override
    void selectAll() {
        if (!Mod::get()->getSettingValue<bool>("enabled") ||
            !Mod::get()->getSettingValue<bool>("fix-select-filter")) {
            EditorUI::selectAll();
            return;
        }

        auto gm = GameManager::sharedState();
        bool filterEnabled = gm->getGameVariable("0064"); // Select Filter ativo no GD
        if (!filterEnabled || !m_editorLayer || !m_editorLayer->m_objects) {
            EditorUI::selectAll();
            return;
        }

        int filterObjectID = gm->getIntGameVariable("0005"); // Object ID do filtro
        int currentLayer = m_editorLayer->m_currentLayer;

        auto filtered = CCArray::create();
        for (auto* obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
            if (!obj) continue;
            if (currentLayer != -1 && obj->m_editorLayer != currentLayer && obj->m_editorLayer2 != currentLayer) {
                continue;
            }
            if (filterObjectID > 0 && obj->m_objectID != filterObjectID) {
                continue;
            }
            filtered->addObject(obj);
        }

        this->deselectAll();
        if (filtered->count() > 0) {
            this->selectObjects(filtered, false);
        }
    }
};

class $modify(CreatorHelperEditorLayer, LevelEditorLayer) {
    struct Fields {
        CCDrawNode* m_helperDraw = nullptr;
    };

    $override
    void updateVisibility(float dt) {
        LevelEditorLayer::updateVisibility(dt);

        if (!m_fields->m_helperDraw) {
            m_fields->m_helperDraw = CCDrawNode::create();
            this->addChild(m_fields->m_helperDraw, 999998);
        }

        auto drawNode = m_fields->m_helperDraw;
        drawNode->clear();

        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        if (!m_editorUI) return;

        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) return;

        bool doStaticTrace = Mod::get()->getSettingValue<bool>("static-camera-trace");
        bool doPortalPreview = Mod::get()->getSettingValue<bool>("portal-preview") && g_previewToggleActive;

        // Verifica se Trace Out / Trace In esta ligado nas opcoes do editor (variavel 0056 / 0057)
        auto gm = GameManager::sharedState();
        bool traceOut = gm->getGameVariable("0056");
        bool traceIn = gm->getGameVariable("0057");

        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            if (!obj) continue;

            // 1. Preview de altura teto/chao para portais selecionados
            float boundHeight = 0.0f;
            if (doPortalPreview && isBoundedGamemodePortal(obj->m_objectID, boundHeight)) {
                CCPoint pos = obj->getPosition();
                float halfH = boundHeight * 0.5f;
                float topY = pos.y + halfH;
                float botY = pos.y - halfH;
                float spanX = 450.0f;

                ccColor4F lineCol = ccc4f(0.2f, 0.9f, 1.0f, 0.75f);
                drawNode->drawSegment(ccp(pos.x - 60.0f, topY), ccp(pos.x + spanX, topY), 1.0f, lineCol);
                drawNode->drawSegment(ccp(pos.x - 60.0f, botY), ccp(pos.x + spanX, botY), 1.0f, lineCol);
                drawNode->drawSegment(ccp(pos.x, botY), ccp(pos.x, topY), 0.75f, ccc4f(0.2f, 0.9f, 1.0f, 0.4f));
            }

            // 2. Trace In / Trace Out para Static Camera (ID 1914)
            if (doStaticTrace && (traceOut || traceIn) && obj->m_objectID == 1914 && m_objects) {
                if (auto eff = typeinfo_cast<EffectGameObject*>(obj)) {
                    int targetGID = eff->m_targetGroupID;
                    if (targetGID > 0) {
                        CCPoint startPos = obj->getPosition();
                        ccColor4F traceCol = ccc4f(0.0f, 1.0f, 0.45f, 0.85f);

                        for (auto* target : CCArrayExt<GameObject*>(m_objects)) {
                            if (!target || target == obj) continue;
                            if (objectHasGroup(target, targetGID)) {
                                CCPoint endPos = target->getPosition();
                                drawNode->drawSegment(startPos, endPos, 1.0f, traceCol);
                                drawNode->drawDot(endPos, 3.0f, traceCol);
                            }
                        }
                    }
                }
            }
        }
    }
};
