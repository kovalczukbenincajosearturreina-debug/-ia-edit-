#pragma once
#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>

using namespace geode::prelude;

class AIPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    TextInput* m_input = nullptr;
    CCLabelBMFont* m_status = nullptr;
    CCMenuItemSpriteExtra* m_sendBtn = nullptr;
    async::TaskHolder<web::WebResponse> m_task;
    bool m_busy = false;

    bool init(EditorUI* ui);
    void onSend(CCObject*);
    void setStatus(std::string const& text, ccColor3B color);
    void setBusy(bool busy);
    std::string buildSystemPrompt();
    std::string buildUserPrompt(std::string const& wish);
    void handleResponse(web::WebResponse* res);
    int applyObjects(matjson::Value const& root, int& rejected);

public:
    static AIPopup* create(EditorUI* ui);
};
