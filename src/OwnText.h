// Biscotti's own labels, with US English available before the title's message packs load.
#pragma once

#include "Messages.h"
#include "owntext/EU_Dutch.h"
#include "owntext/EU_English.h"
#include "owntext/EU_French.h"
#include "owntext/EU_German.h"
#include "owntext/EU_Italian.h"
#include "owntext/EU_Portuguese.h"
#include "owntext/EU_Russian.h"
#include "owntext/EU_Spanish.h"
#include "owntext/JP_Japanese.h"
#include "owntext/US_French.h"
#include "owntext/US_Portuguese.h"
#include "owntext/US_Spanish.h"

namespace BiscottiWeb {

inline const std::map<std::string, std::string>& ownTextUSEnglish()
{
    static const std::map<std::string, std::string> english {
        { "Own_AdList_Blocked", "%ls blocked this page" },
        { "Own_AdList_Canceled", "Update canceled" },
        { "Own_AdList_Credit", "Lists by The EasyList authors (https://easylist.to/)" },
        { "Own_AdList_Download", "Downloading %ls, %ls MB" },
        { "Own_AdList_DownloadTotal", "Downloading %ls, %ls of %ls MB" },
        { "Own_AdList_InvalidDownload", "The file wasn't a filter list" },
        { "Own_AdList_InvalidLocal", "adblock.txt isn't a filter list" },
        { "Own_AdList_JoinNames", "%ls and %ls" },
        { "Own_AdList_ListUpdated", "List: %ls, updated %ls, %ls rules" },
        { "Own_AdList_ListsUpdated", "Lists: %ls, updated %ls, %ls rules" },
        { "Own_AdList_None", "No list yet" },
        { "Own_AdList_OverLimit", "The list is over 4 MB, so it isn't used" },
        { "Own_AdList_OwnList", "List: your own adblock.txt" },
        { "Own_AdList_Reading", "Reading the list..." },
        { "Own_AdList_SaveFailed", "Couldn't save the list to the SD card" },
        { "Own_AdList_TooBig", "Too big" },
        { "Own_AdList_Unreachable", "Couldn't reach %ls" },
        { "Own_AdList_Unreadable", "The list couldn't be read" },
        { "Own_Common_Off", "Off" },
        { "Own_Common_On", "On" },
        { "Own_Config_BlockAds", "Block Ads" },
        { "Own_Config_BlockTrackers", "Also Block Trackers (EasyPrivacy)" },
        { "Own_Config_DeleteLoginsFailed", "The user names and passwords may not\nhave been deleted from the SD Card." },
        { "Own_Config_DeleteSiteData", "Also delete the saved pages and the\ndata that web sites keep on this\nconsole, such as site storage?\n\nBookmarks and settings stay." },
        { "Own_Config_DiscardChanges", "Discard the changes you made?" },
        { "Own_Config_NoSettings", "There aren't any settings yet." },
        { "Own_Config_ResetFailed", "Some save data couldn't be deleted\nfrom the SD Card.\n\nThe browser will now close." },
        { "Own_Config_SiteDataDeleted", "Saved pages and site data deleted." },
        { "Own_Config_UpdateListBtn", "Update List" },
        { "Own_Config_Version", "Biscotti Web %ls %ls" },
        { "Own_Date_Apr", "Apr" },
        { "Own_Date_Aug", "Aug" },
        { "Own_Date_Dec", "Dec" },
        { "Own_Date_Feb", "Feb" },
        { "Own_Date_Jan", "Jan" },
        { "Own_Date_Jul", "Jul" },
        { "Own_Date_Jun", "Jun" },
        { "Own_Date_Mar", "Mar" },
        { "Own_Date_May", "May" },
        { "Own_Date_MonthDay", "%ls %ls" },
        { "Own_Date_Nov", "Nov" },
        { "Own_Date_Oct", "Oct" },
        { "Own_Date_Sep", "Sep" },
        { "Own_Dialog_AnotherTab", "Another tab:\n%ls" },
        { "Own_Dialog_AnotherTabHost", "Another tab, %ls:\n%ls" },
        { "Own_Dialog_DeleteBtn", "Delete" },
        { "Own_Dialog_DiscardBtn", "Discard" },
        { "Own_Dialog_LeaveBtn", "Leave" },
        { "Own_Dialog_LeavePage", "Are you sure you want to leave this page?" },
        { "Own_Dialog_LeaveTitle", "Leave this site?" },
        { "Own_Dialog_NoBtn", "No" },
        { "Own_Dialog_RemoveBtn", "Remove" },
        { "Own_Dialog_StayBtn", "Stay" },
        { "Own_FileType_Audio", "audio" },
        { "Own_FileType_Files", "%ls files" },
        { "Own_FileType_Images", "images" },
        { "Own_FileType_Line", "\n\nFile type: %ls" },
        { "Own_FileType_More", "%ls, more" },
        { "Own_FileType_Text", "text" },
        { "Own_FileType_Video", "video" },
        { "Own_Find_NextBtn", "Next" },
        { "Own_Find_NextCountBtn", "Next %ls" },
        { "Own_Find_PreviousBtn", "Previous" },
        { "Own_History_ClearBtn", "Clear" },
        { "Own_History_DeleteAll", "Delete all the pages in the history?" },
        { "Own_History_Empty", "No pages in the history yet." },
        { "Own_History_NoPages", "There are no pages in the history." },
        { "Own_History_RemovePage", "Remove this page from the history?" },
        { "Own_History_Title", "History" },
        { "Own_History_Today", "Today" },
        { "Own_History_Yesterday", "Yesterday" },
        { "Own_Keyboard_FindGuide", "Find on Page" },
        { "Own_Language_Arabic", "Arabic" },
        { "Own_Language_Chinese", "Chinese" },
        { "Own_Language_Dutch", "Dutch" },
        { "Own_Language_English", "English" },
        { "Own_Language_French", "French" },
        { "Own_Language_German", "German" },
        { "Own_Language_Hindi", "Hindi" },
        { "Own_Language_Italian", "Italian" },
        { "Own_Language_Japanese", "Japanese" },
        { "Own_Language_Korean", "Korean" },
        { "Own_Language_Polish", "Polish" },
        { "Own_Language_Portuguese", "Portuguese" },
        { "Own_Language_Russian", "Russian" },
        { "Own_Language_Spanish", "Spanish" },
        { "Own_Language_Swedish", "Swedish" },
        { "Own_Manual_BackForward", "Back and forward" },
        { "Own_Manual_TvCurtain", "TV curtain" },
        { "Own_Memory_OpenVideo", "This page is using more memory than\nthe console has room for.\n\nTry opening just the video?\nBack returns to this page." },
        { "Own_Memory_Reload", "This page is using more memory than\nthe console has room for.\n\nTry reloading the page?" },
        { "Own_Memory_VideoOnlyBtn", "Video Only" },
        { "Own_Notice_AccountUnreadable", "The user account couldn't be read, so\nthe bookmarks and settings shared by\nall users are in use until the next start." },
        { "Own_Notice_BookmarksNotSaved", "Bookmarks can't be saved to the SD Card\nright now, so changes last only until\nthe browser closes." },
        { "Own_Notice_CookiesNotSaved", "Cookies can't be saved to the SD Card\nright now, so you may need to sign in\nagain next time." },
        { "Own_Notice_LoginsNotSaved", "User names and passwords can't be\nsaved to the SD Card right now, so\nthey last only until the browser closes." },
        { "Own_Notice_LoginsUnreadable", "The saved user names and passwords\ncouldn't be read on this console, so\nthey were kept in a separate file." },
        { "Own_Notice_SettingsNotSaved", "Settings can't be saved to the SD Card\nright now, so they last only until\nthe browser closes." },
        { "Own_Player_Audio", "Audio: %ls" },
        { "Own_Player_AudioFailed", "This audio track can't be played." },
        { "Own_Player_AutoQuality", "Auto" },
        { "Own_Player_AutoQualityCurrent", "Auto (%ls)" },
        { "Own_Player_CC", "CC" },
        { "Own_Player_Captions", "Subtitles/CC: %ls" },
        { "Own_Player_HQ", "HQ" },
        { "Own_Player_Loop", "Loop: %ls" },
        { "Own_Player_NormalSpeed", "Normal" },
        { "Own_Player_Quality", "Quality: %ls" },
        { "Own_Player_QualityBitrate", "%ls (%ls Mbps)" },
        { "Own_Player_Resolution", "%lsp%ls" },
        { "Own_Player_Speed", "Speed: %ls" },
        { "Own_Player_SpeedMultiplier", "%lsx" },
        { "Own_Player_SpeedPaused", "Speed: Paused" },
        { "Own_Player_Track", "Track %ls" },
        { "Own_Player_TrackLanguage", "%ls (%ls)" },
        { "Own_Player_Variant", "Variant %ls" },
        { "Own_Start_DownloadBrowser", "Download it again from Nintendo eShop, then start Biscotti Web." },
        { "Own_Start_EngineFailed", "the engine thread didn't start" },
        { "Own_Start_LayoutsUnreadable", "Its layout files didn't read (%ls)." },
        { "Own_Start_NeedsBrowser", "Biscotti Web needs the Internet Browser." },
        { "Own_Start_NoBrowser", "The Internet Browser isn't on this console." },
        { "Own_Start_TextUnreadable", "Its text files didn't read." },
        { "Own_Tab_TooMany", "Too many tabs are open.\n\nClose one to open another." },
        { "Own_TvInfo_History", "Displaying history..." },
        { "Own_UserAgent_3DS", "Nintendo 3DS" },
        { "Own_UserAgent_Android", "Android" },
        { "Own_UserAgent_AndroidTablet", "Android - Tablet" },
        { "Own_UserAgent_Chrome", "Chrome" },
        { "Own_UserAgent_Default", "Default (WebKit)" },
        { "Own_UserAgent_Firefox", "Firefox" },
        { "Own_UserAgent_IE", "Internet Explorer" },
        { "Own_UserAgent_IETouch", "Internet Explorer - Touch" },
        { "Own_UserAgent_IPad", "iPad" },
        { "Own_UserAgent_IPhone", "iPhone" },
        { "Own_UserAgent_Safari", "Safari" },
        { "Own_UserAgent_Wii", "Wii" },
    };
    return english;
}

// A null table selects US English, including before the message packs load.
inline const std::map<std::string, std::string>*& activeOwnTextPack()
{
    static const std::map<std::string, std::string>* pack = nullptr;
    return pack;
}

inline void setOwnTextPack(const std::string& pack)
{
    static const struct {
        const char* name;
        const std::map<std::string, std::string>& (*table)();
    } packs[] = {
        { "EU_Dutch", ownTextEUDutch },
        { "EU_English", ownTextEUEnglish },
        { "EU_French", ownTextEUFrench },
        { "EU_German", ownTextEUGerman },
        { "EU_Italian", ownTextEUItalian },
        { "EU_Portuguese", ownTextEUPortuguese },
        { "EU_Russian", ownTextEURussian },
        { "EU_Spanish", ownTextEUSpanish },
        { "JP_Japanese", ownTextJPJapanese },
        { "US_French", ownTextUSFrench },
        { "US_Portuguese", ownTextUSPortuguese },
        { "US_Spanish", ownTextUSSpanish },
    };
    activeOwnTextPack() = nullptr;
    for (const auto& entry : packs) {
        if (pack == entry.name) {
            activeOwnTextPack() = &entry.table();
            return;
        }
    }
}

// Read the selected pack first, then US English, then the label itself.
inline std::string ownText(const std::string& label)
{
    if (const auto* local = activeOwnTextPack()) {
        auto found = local->find(label);
        if (found != local->end())
            return found->second;
    }
    const auto& english = ownTextUSEnglish();
    auto found = english.find(label);
    return found == english.end() ? label : found->second;
}

inline std::string ownText(const std::string& label, const std::vector<std::string>& values)
{
    return fillText(ownText(label), values);
}

} // namespace BiscottiWeb
