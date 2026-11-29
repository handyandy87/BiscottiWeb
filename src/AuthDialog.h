// The console browser's DAuthentication, for a server or proxy that answers 401 or 407 with a
// Basic or Digest challenge: User Name and Password fields, Login and Cancel. The engine hands over
// the challenge and takes back the credentials or a refusal; WebKit decides what to do with a wrong
// pair and asks again, so each ask here counts as one more try at the same host and realm. A user
// name or password never goes in a log line, and the realm only as its length, since sites put a
// person's name in it.

#pragma once

#include "Messages.h"

#include "DialogForm.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <string>

namespace BiscottiWeb {

constexpr size_t kAuthUserField = 0;
constexpr size_t kAuthPasswordField = 1;
// The dialog's buttons in the order they're drawn.
constexpr int kAuthCancel = 0;
constexpr int kAuthLogin = 1;

class AuthFlow {
public:
    struct Hooks {
        std::function<void(const std::string& user, const std::string& password)> authenticate;
        std::function<void()> cancel;
        std::function<void(const std::string&)> log;
    };

    explicit AuthFlow(Hooks hooks)
        : m_hooks(std::move(hooks))
    {
    }

    struct Challenge {
        std::string host;
        std::string realm;
        bool proxy { false };
    };

    // The engine wants credentials for realm at host. Gives the form for the dialog, or nothing
    // when a dialog for this tab is up already: the engine keeps only the newest challenge, so the
    // answer goes to it when it's the same host and realm, and otherwise answer() says to ask again.
    // Another try at the same challenge has the user name from the last one in, and the password
    // empty.
    std::optional<DialogForm> request(const std::string& host, const std::string& realm, bool proxy)
    {
        std::string who = host + "/" + realm + (proxy ? "/proxy" : "");
        m_newest = { host, realm, proxy };
        m_tries = who == m_who ? m_tries + 1 : 1;
        if (who != m_who)
            wipe(m_user);
        m_who = who;
        say(std::string("auth: ") + (proxy ? "the proxy" : host) + " asks for a user name and password, realm of " + std::to_string(realm.size())
            + " characters, try " + std::to_string(m_tries) + (m_open ? ", dialog already up" : ""));
        if (m_open)
            return std::nullopt;
        m_open = true;
        m_formWho = who;
        DialogForm form;
        form.fields.push_back({ stockText("Dialog_Authentication_UserName"), m_tries > 1 ? m_user : std::string(), false });
        form.fields.push_back({ stockText("Dialog_Authentication_Password"), "", true });
        return form;
    }

    // The dialog was answered with button, over the form as it stands. Login hands the fields to the
    // engine, Cancel refuses. The form's copy of what was typed is wiped either way. True when another
    // host or realm asked while it was up: nothing went to the engine, and newest() needs a dialog
    // of its own.
    bool answer(int button, DialogForm& form)
    {
        if (!m_open)
            return false;
        m_open = false;
        bool replaced = m_formWho != m_who;
        if (replaced) {
            say("auth: another host or realm asked while the dialog was up, asking again for it");
            wipe(m_user);
            m_tries = 0;
            m_who.clear();
        } else if (button == kAuthLogin && form.fields.size() > kAuthPasswordField) {
            say("auth: signing in, user name of " + std::to_string(form.fields[kAuthUserField].text.size()) + " characters");
            wipe(m_user);
            m_user = form.fields[kAuthUserField].text;
            if (m_hooks.authenticate)
                m_hooks.authenticate(form.fields[kAuthUserField].text, form.fields[kAuthPasswordField].text);
        } else {
            say("auth: canceled");
            wipe(m_user);
            m_tries = 0;
            m_who.clear();
            if (m_hooks.cancel)
                m_hooks.cancel();
        }
        for (auto& field : form.fields)
            std::fill(field.text.begin(), field.text.end(), '\0');
        form.fields.clear();
        return replaced;
    }

    // The tab's page went away with the dialog up.
    void abandon()
    {
        m_open = false;
        m_tries = 0;
        m_who.clear();
        wipe(m_user);
    }

    bool open() const { return m_open; }
    const Challenge& newest() const { return m_newest; }
    int tries() const { return m_tries; }
    // The last request was another try at a challenge already answered with Login.
    bool retry() const { return m_tries > 1; }

private:
    static void wipe(std::string& text)
    {
        std::fill(text.begin(), text.end(), '\0');
        text.clear();
    }

    void say(const std::string& line)
    {
        if (m_hooks.log)
            m_hooks.log(line);
    }

    Hooks m_hooks;
    bool m_open { false };
    int m_tries { 0 };
    std::string m_who;
    // Who the open dialog's form was made for.
    std::string m_formWho;
    Challenge m_newest;
    // The user name the last Login sent for m_who, for the next try's field.
    std::string m_user;
};

} // namespace BiscottiWeb
