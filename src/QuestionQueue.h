// A box that only says something, with one button and nothing to do when it's answered, is held back
// when the same one is up or waiting already. A page that raises one over and over, a download it
// asks for on every load, then gets one box and not a row of them to click through.

#pragma once

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace BiscottiWeb {

// waiting is the questions up or queued, each with text, buttons, title and answered.
template <class Questions>
bool noticeAlreadyWaiting(const Questions& waiting, const std::string& text, const std::vector<std::string>& buttons, const std::string& title,
    const std::function<void(int)>& answered)
{
    if (answered || buttons.size() != 1)
        return false;
    return std::any_of(waiting.begin(), waiting.end(), [&](const auto& question) {
        return !question.answered && question.text == text && question.buttons == buttons && question.title == title;
    });
}

} // namespace BiscottiWeb
