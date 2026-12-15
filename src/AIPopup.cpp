#include "AIPopup.hpp"
#include <set>
#include <algorithm>

namespace {
    std::set<int>& decoIds() {
        static std::set<int> ids;
        return ids;
    }
    int s_scannedUpTo = 0;

    void scanDecoIds(int maxId) {
        if (maxId <= s_scannedUpTo) return;
        for (int id = s_scannedUpTo + 1; id <= maxId; ++id) {
            auto obj = GameObject::createWithKey(id);
            if (!obj) continue;
            if (obj->m_objectType == GameObjectType::Decoration) {
                decoIds().insert(id);
            }
        }
        s_scannedUpTo = maxId;
    }

    std::string rangesString(std::set<int> const& ids) {
        std::string out;
        auto it = ids.begin();
        while (it != ids.end()) {
            int start = *it, prev = *it;
            ++it;
            while (it != ids.end() && *it == prev + 1) { prev = *it; ++it; }
            if (!out.empty()) out += ",";
            out += (start == prev) ? fmt::format("{}", start) : fmt::format("{}-{}", start, prev);
        }
        return out;
    }

    int layerFromString(std::string const& s, int fallback) {
        if (s == "b4") return -3;
        if (s == "b3") return -1;
        if (s == "b2") return 1;
        if (s == "b1") return 3;
        if (s == "t1") return 5;
        if (s == "t2") return 7;
        if (s == "t3") return 9;
        return fallback;
    }

    constexpr ccColor3B RED{255, 100, 100};
    constexpr ccColor3B GREEN{130, 255, 130};
    constexpr ccColor3B YELLOW{255, 230, 120};
}

AIPopup* AIPopup::create(EditorUI* ui) {
    auto ret = new AIPopup();
    if (ret->init(ui)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool AIPopup::init(EditorUI* ui) {
    if (!Popup::init(380.f, 230.f)) return false;
    m_editorUI = ui;
    this->setTitle("AI Decorator");

    auto size = m_mainLayer->getContentSize();

    auto hint = CCLabelBMFont::create("Descreva como voce quer a decoracao:", "chatFont.fnt");
    hint->setScale(.8f);
    hint->setPosition({size.width / 2, size.height - 55.f});
    m_mainLayer->addChild(hint);

    m_input = TextInput::create(340.f, "Ex: tema neon roxo, estrelas no fundo, correntes no teto", "chatFont.fnt");
    m_input->setMaxCharCount(400);
    m_input->setPosition({size.width / 2, size.height / 2 + 10.f});
    m_input->setString(Mod::get()->getSavedValue<std::string>("last-prompt", ""));
    m_mainLayer->addChild(m_input);

    m_status = CCLabelBMFont::create("Se houver objetos selecionados, so a area deles sera decorada.", "chatFont.fnt");
    m_status->setScale(.6f);
    m_status->setColor(YELLOW);
    m_status->setPosition({size.width / 2, 78.f});
    m_mainLayer->addChild(m_status);

    auto spr = ButtonSprite::create("Decorar!", "goldFont.fnt", "GJ_button_01.png", .8f);
    m_sendBtn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(AIPopup::onSend));
    m_sendBtn->setPosition({size.width / 2, 40.f});
    m_buttonMenu->addChild(m_sendBtn);

    return true;
}

void AIPopup::setStatus(std::string const& text, ccColor3B color) {
    m_status->setString(text.c_str());
    m_status->setColor(color);
}

void AIPopup::setBusy(bool busy) {
    m_busy = busy;
    m_sendBtn->setEnabled(!busy);
    m_sendBtn->setOpacity(busy ? 120 : 255);
}

std::string AIPopup::buildSystemPrompt() {
    int maxObjs = static_cast<int>(Mod::get()->getSettingValue<int64_t>("max-objects"));
    int scanMax = static_cast<int>(Mod::get()->getSettingValue<int64_t>("scan-max-id"));
    auto hints = Mod::get()->getSettingValue<std::string>("deco-hints");

    std::string ids;
    if (scanMax > 0) {
        scanDecoIds(scanMax);
        ids = rangesString(decoIds());
    }

    std::string p;
    p += "You are a Geometry Dash (2.2) level decorator embedded in the level editor. ";
    p += "The user describes the style they want and you return decoration objects to place.\n\n";
    p += "COORDINATES: 1 grid block = 30 units. x grows to the right, y grows upward. ";
    p += "The first block row above the ground has its center at y=15. A typical level is about 300-600 units tall.\n\n";
    p += "RULES:\n";
    p += "- Output ONLY one JSON object, no markdown, no explanation.\n";
    p += fmt::format("- Return at most {} objects.\n", maxObjs);
    p += "- Use ONLY decoration object IDs (no hitbox). ";
    if (!ids.empty()) p += "Allowed IDs: " + ids + ".\n";
    else p += "Use only IDs you are sure are pure decoration.\n";
    p += "- Never cover or block the player's path: place decoration behind the gameplay (layer b4/b3/b2) ";
    p += "or outside the playable corridor, and keep a clear view of hazards and orbs/pads.\n";
    p += "- Follow the rhythm of the level: put details near gameplay objects, add variety in scale/rotation, and keep a consistent theme.\n";
    p += "- Stay inside the given region (x range) and do not overlap objects too heavily.\n\n";
    if (!hints.empty()) p += "USER HINTS ABOUT IDS: " + hints + "\n\n";
    p += "OUTPUT FORMAT:\n";
    p += "{\"objects\":[{\"i\":<id>,\"x\":<float>,\"y\":<float>,\"r\":<rotation degrees, optional>,";
    p += "\"s\":<scale, optional, 1=normal>,\"c\":<color channel id, optional>,\"l\":<\"b4\"|\"b3\"|\"b2\"|\"b1\"|\"t1\"|\"t2\"|\"t3\", optional>}]}";
    return p;
}

std::string AIPopup::buildUserPrompt(std::string const& wish) {
    auto lel = m_editorUI->m_editorLayer;

    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
    std::vector<GameObject*> gameplay;
    int decoCount = 0, total = 0;

    auto selected = m_editorUI->getSelectedObjects();
    bool useSelection = selected && selected->count() > 0;

    auto consider = [&](GameObject* obj) {
        auto pos = obj->getPosition();
        minX = std::min(minX, pos.x); maxX = std::max(maxX, pos.x);
        minY = std::min(minY, pos.y); maxY = std::max(maxY, pos.y);
    };

    if (useSelection) {
        for (auto obj : CCArrayExt<GameObject*>(selected)) consider(obj);
    }

    for (auto obj : CCArrayExt<GameObject*>(lel->m_objects)) {
        total++;
        if (!useSelection) consider(obj);
        if (obj->m_objectType == GameObjectType::Decoration) { decoCount++; continue; }
        if (obj->m_objectType == GameObjectType::Solid ||
            obj->m_objectType == GameObjectType::Hazard ||
            obj->m_objectType == GameObjectType::Slope) {
            auto pos = obj->getPosition();
            if (!useSelection || (pos.x >= minX - 60 && pos.x <= maxX + 60)) gameplay.push_back(obj);
        }
    }

    if (total == 0) { minX = 0; maxX = 600; minY = 0; maxY = 300; }

    size_t step = std::max<size_t>(1, gameplay.size() / 200);
    std::string sample;
    for (size_t i = 0; i < gameplay.size(); i += step) {
        auto o = gameplay[i];
        auto pos = o->getPosition();
        const char* t = o->m_objectType == GameObjectType::Hazard ? "H" :
                        o->m_objectType == GameObjectType::Slope ? "S" : "B";
        sample += fmt::format("{},{},{},{};", o->m_objectID, static_cast<int>(pos.x), static_cast<int>(pos.y), t);
    }

    std::string p;
    p += "User request: " + wish + "\n\n";
    p += fmt::format("Region to decorate: x from {} to {}, y from {} to {}.\n",
        static_cast<int>(minX) - 60, static_cast<int>(maxX) + 60,
        static_cast<int>(minY) - 120, static_cast<int>(maxY) + 240);
    p += useSelection ? "(The region comes from the user's current selection.)\n" : "(The region is the whole level.)\n";
    p += fmt::format("Level stats: {} objects total, {} already decoration, {} gameplay objects in region.\n",
        total, decoCount, gameplay.size());
    p += "Gameplay objects sample as id,x,y,type (B=block, H=hazard, S=slope):\n" + sample + "\n";
    return p;
}

void AIPopup::onSend(CCObject*) {
    if (m_busy) return;

    auto wish = m_input->getString();
    if (wish.empty()) {
        setStatus("Escreva como voce quer a decoracao!", RED);
        return;
    }
    auto key = Mod::get()->getSettingValue<std::string>("api-key");
    if (key.empty()) {
        setStatus("Coloque sua chave da API nas configuracoes do mod.", RED);
        return;
    }

    Mod::get()->setSavedValue("last-prompt", wish);
    setStatus("Escaneando objetos e pensando... aguarde", YELLOW);
    setBusy(true);

    auto model = Mod::get()->getSettingValue<std::string>("model");
    auto url = Mod::get()->getSettingValue<std::string>("api-url");

    matjson::Value body;
    body["model"] = model;
    body["max_tokens"] = 12000;
    body["system"] = buildSystemPrompt();
    auto msgs = matjson::Value::array();
    matjson::Value m;
    m["role"] = "user";
    m["content"] = buildUserPrompt(wish);
    msgs.push(m);
    body["messages"] = msgs;

    web::WebRequest req;
    req.header("x-api-key", key);
    req.header("anthropic-version", "2023-06-01");
    req.header("content-type", "application/json");
    req.timeout(std::chrono::seconds(180));
    req.bodyJSON(body);

    m_task.spawn(req.post(url), [this](web::WebResponse res) {
        this->handleResponse(&res);
    });
}

void AIPopup::handleResponse(web::WebResponse* res) {
    setBusy(false);

    if (!res->ok()) {
        log::error("AI Decorator HTTP {}: {}", res->code(), res->string().unwrapOr(""));
        setStatus(fmt::format("Erro HTTP {} (veja a chave/modelo/log)", res->code()), RED);
        return;
    }

    auto parsed = res->json();
    if (!parsed) {
        setStatus("Resposta invalida da API.", RED);
        return;
    }
    auto json = parsed.unwrap();

    std::string text;
    auto content = json["content"].asArray().unwrapOr(std::vector<matjson::Value>{});
    for (auto& part : content) {
        if (part["type"].asString().unwrapOr("") == "text") {
            text += part["text"].asString().unwrapOr("");
        }
    }

    auto first = text.find('{');
    auto last = text.rfind('}');
    if (first == std::string::npos || last == std::string::npos || last < first) {
        log::error("AI Decorator sem JSON: {}", text);
        setStatus("A IA nao devolveu um JSON valido.", RED);
        return;
    }

    auto objs = matjson::parse(text.substr(first, last - first + 1));
    if (!objs) {
        log::error("AI Decorator JSON quebrado: {}", text);
        setStatus("JSON da IA veio incompleto. Tente de novo.", RED);
        return;
    }

    int rejected = 0;
    int created = applyObjects(objs.unwrap(), rejected);
    if (created == 0) {
        setStatus("Nenhum objeto foi criado. Tente descrever diferente.", RED);
    } else {
        setStatus(fmt::format("Pronto! {} objetos criados ({} descartados). Ctrl+Z desfaz.", created, rejected), GREEN);
    }
}

int AIPopup::applyObjects(matjson::Value const& root, int& rejected) {
    auto lel = m_editorUI->m_editorLayer;
    int maxObjs = static_cast<int>(Mod::get()->getSettingValue<int64_t>("max-objects"));
    bool filterIds = !decoIds().empty();

    auto list = root["objects"].asArray().unwrapOr(std::vector<matjson::Value>{});
    auto createdArr = CCArray::create();
    int count = 0;

    for (auto& o : list) {
        if (count >= maxObjs) break;

        int id = static_cast<int>(o["i"].asInt().unwrapOr(0));
        float x = static_cast<float>(o["x"].asDouble().unwrapOr(0));
        float y = static_cast<float>(o["y"].asDouble().unwrapOr(0));
        if (id <= 0) continue;

        if (filterIds && !decoIds().count(id)) { rejected++; continue; }

        auto obj = lel->createObject(id, ccp(x, y), false);
        if (!obj) { rejected++; continue; }

        if (obj->m_objectType != GameObjectType::Decoration) {
            lel->removeObject(obj, true);
            rejected++;
            continue;
        }

        if (o.contains("r")) {
            obj->setRotation(static_cast<float>(o["r"].asDouble().unwrapOr(0)));
        }
        if (o.contains("s")) {
            float s = static_cast<float>(o["s"].asDouble().unwrapOr(1));
            s = std::clamp(s, 0.1f, 8.f);
            obj->updateCustomScaleX(s);
            obj->updateCustomScaleY(s);
        }
        if (o.contains("c")) {
            int c = static_cast<int>(o["c"].asInt().unwrapOr(0));
            if (c > 0 && obj->m_baseColor) obj->m_baseColor->m_colorID = c;
        }
        if (o.contains("l")) {
            int z = layerFromString(o["l"].asString().unwrapOr(""), 99);
            if (z != 99) obj->m_zLayer = static_cast<ZLayer>(z);
        }

        lel->addToUndoList(UndoObject::create(obj, UndoCommand::New), false);
        createdArr->addObject(obj);
        count++;
    }

    if (count > 0) m_editorUI->selectObjects(createdArr, true);
    return count;
}
