// Mac checks of AuthDialog.h: a fake engine tab that asks the way WebKit does, over a fake server
// that wants Basic or Digest credentials, and what the log is allowed to say.
#include "StockMessages.h"

#include "../src/AuthDialog.h"

#include <cstdio>
#include <functional>
#include <vector>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

namespace {

// The engine's side: a challenge waits for authenticate() or cancel(), a wrong pair asks again,
// and a right one loads the page.
struct FakeTab {
    enum class Scheme { Basic, Digest };
    Scheme scheme { Scheme::Basic };
    std::string host { "files.example" };
    std::string realm { "Andy's NAS" };
    std::string user { "andy" };
    std::string password { "hunter2 & co" };
    bool challenged { false };
    bool loaded { false };
    bool refused { false };
    std::vector<std::string> sent;
    std::function<void()> ask;

    // What the server compares: the pair as Basic sends it, or a hash that has the realm in it, as
    // Digest's first step does.
    std::string proof(const std::string& u, const std::string& p) const
    {
        return scheme == Scheme::Basic ? u + ":" + p : std::to_string(std::hash<std::string>()(u + ":" + realm + ":" + p));
    }
    void challenge()
    {
        challenged = true;
        ask();
    }
    void authenticate(const std::string& u, const std::string& p)
    {
        if (!challenged)
            return;
        challenged = false;
        sent.push_back(u + "|" + p);
        if (proof(u, p) == proof(user, password))
            loaded = true;
        else
            challenge();
    }
    void cancel()
    {
        if (!challenged)
            return;
        challenged = false;
        refused = true;
    }
};

struct Rig {
    FakeTab tab;
    std::vector<std::string> log;
    AuthFlow flow;
    std::optional<DialogForm> form;
    Rig(FakeTab::Scheme scheme = FakeTab::Scheme::Basic)
        : flow({ [this](const std::string& u, const std::string& p) { tab.authenticate(u, p); }, [this] { tab.cancel(); },
              [this](const std::string& line) { log.push_back(line); } })
    {
        tab.scheme = scheme;
        tab.ask = [this] { form = flow.request(tab.host, tab.realm, false); };
    }
    // The person fills the form and taps a button.
    void fill(const std::string& u, const std::string& p, int button)
    {
        CHECK(form.has_value());
        form->fields[kAuthUserField].text = u;
        form->fields[kAuthPasswordField].text = p;
        DialogForm answered = *form;
        form.reset();
        flow.answer(button, answered);
        CHECK(answered.fields.empty());
    }
};

bool logHas(const Rig& rig, const std::string& what)
{
    for (auto& line : rig.log)
        if (line.find(what) != std::string::npos)
            return true;
    return false;
}

} // namespace

int main()
{
    if (!loadStockMessages())
        return 0;
    for (auto scheme : { FakeTab::Scheme::Basic, FakeTab::Scheme::Digest }) {
        Rig rig(scheme);
        rig.tab.challenge();
        CHECK(rig.form.has_value());
        CHECK(rig.form->fields.size() == 2);
        CHECK(rig.form->fields[kAuthUserField].label == stockText("Dialog_Authentication_UserName"));
        CHECK(rig.form->fields[kAuthPasswordField].label == stockText("Dialog_Authentication_Password"));
        CHECK(!rig.form->fields[kAuthUserField].secret);
        CHECK(rig.form->fields[kAuthPasswordField].secret);
        CHECK(rig.flow.open());
        CHECK(!rig.flow.retry());
        // A wrong pair: the engine asks again and the dialog comes back with the user name kept and
        // the password empty.
        rig.fill("andy", "wrong", kAuthLogin);
        CHECK(!rig.tab.loaded);
        CHECK(rig.form.has_value());
        CHECK(rig.flow.tries() == 2);
        CHECK(rig.flow.retry());
        CHECK(rig.form->fields[kAuthUserField].text == "andy");
        CHECK(rig.form->fields[kAuthPasswordField].text.empty());
        rig.fill("andy", "hunter2 & co", kAuthLogin);
        CHECK(rig.tab.loaded);
        CHECK(!rig.flow.open());
        // The pair reached the engine unchanged, spaces and all.
        CHECK(rig.tab.sent.size() == 2 && rig.tab.sent[1] == "andy|hunter2 & co");
        // Nothing typed, and nothing of the realm, is in what was logged.
        CHECK(!logHas(rig, "andy"));
        CHECK(!logHas(rig, "hunter2"));
        CHECK(!logHas(rig, "wrong"));
        CHECK(!logHas(rig, "NAS"));
        CHECK(logHas(rig, "realm of 10 characters"));
        CHECK(logHas(rig, "try 2"));
    }

    // Cancel refuses the challenge and the page doesn't load.
    {
        Rig rig;
        rig.tab.challenge();
        rig.fill("andy", "hunter2 & co", kAuthCancel);
        CHECK(rig.tab.refused);
        CHECK(!rig.tab.loaded);
        CHECK(rig.tab.sent.empty());
        CHECK(!rig.flow.open());
        CHECK(logHas(rig, "canceled"));
        CHECK(rig.flow.tries() == 0);
    }

    // A second challenge with the dialog up doesn't stack a second dialog, and the one answer
    // reaches the newest challenge.
    {
        Rig rig;
        rig.tab.challenge();
        rig.form.reset();
        rig.tab.challenge();
        CHECK(!rig.form.has_value());
        CHECK(logHas(rig, "dialog already up"));
        DialogForm typed;
        typed.fields = { { stockText("Dialog_Authentication_UserName"), "andy", false }, { stockText("Dialog_Authentication_Password"), "hunter2 & co", true } };
        rig.flow.answer(kAuthLogin, typed);
        CHECK(rig.tab.loaded);
    }

    // Another host asking with the dialog up replaces the challenge in the engine: what was typed for
    // the first never goes to it, and the second gets a dialog of its own.
    {
        Rig rig;
        rig.tab.challenge();
        auto first = rig.form;
        rig.form.reset();
        rig.tab.host = "other.example";
        rig.tab.realm = "Other";
        rig.tab.challenge();
        CHECK(!rig.form.has_value());
        DialogForm typed = *first;
        typed.fields[kAuthUserField].text = "andy";
        typed.fields[kAuthPasswordField].text = "hunter2 & co";
        CHECK(rig.flow.answer(kAuthLogin, typed));
        CHECK(typed.fields.empty());
        CHECK(rig.tab.sent.empty() && !rig.tab.refused && rig.tab.challenged);
        CHECK(!rig.flow.open());
        CHECK(rig.flow.newest().host == "other.example" && rig.flow.newest().realm == "Other" && !rig.flow.newest().proxy);
        CHECK(logHas(rig, "asking again"));
        // The new dialog is a first try, and its Login reaches the engine.
        auto again = rig.flow.request(rig.flow.newest().host, rig.flow.newest().realm, rig.flow.newest().proxy);
        CHECK(again.has_value() && !rig.flow.retry() && again->fields[kAuthUserField].text.empty());
        rig.form = again;
        rig.fill("andy", "hunter2 & co", kAuthLogin);
        CHECK(rig.tab.loaded && rig.tab.sent.size() == 1);
    }

    // The proxy asks as the proxy, and the host stays out of the line.
    {
        Rig rig;
        rig.tab.ask = [&rig] { rig.form = rig.flow.request("proxy.example", "corp", true); };
        rig.tab.challenge();
        CHECK(logHas(rig, "the proxy asks"));
        CHECK(!logHas(rig, "proxy.example"));
    }

    // An answer with nothing asked does nothing, and abandoning clears the dialog.
    {
        Rig rig;
        DialogForm none;
        rig.flow.answer(kAuthLogin, none);
        CHECK(rig.tab.sent.empty());
        rig.tab.challenge();
        rig.flow.abandon();
        CHECK(!rig.flow.open());
        rig.tab.challenge();
        CHECK(rig.form.has_value());
    }

    if (failures) {
        std::printf("auth-dialog-test: %d failed\n", failures);
        return 1;
    }
    std::printf("auth-dialog-test: ok\n");
    return 0;
}
