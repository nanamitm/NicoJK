#pragma once

#include <atomic>
#include <map>
#include <thread>
#include <WebView2.h>
#include <wrl/client.h>

// パネルカラーリソース管理クラス
class CNicoJKPanelColor
{
public:
	CNicoJKPanelColor();
	~CNicoJKPanelColor();
	bool SetColor(TVTest::CTVTestApp *pApp);
	void SetDelaySetColorFlag() { bDelaySetColor_ = true; }
	bool DelaySetColor(TVTest::CTVTestApp *pApp);
	COLORREF GetPanelText() const { return crPanelText_; }
	COLORREF GetPanelBack() const { return crPanelBack_; }
	COLORREF GetPanelCurTabText() const { return crPanelCurTabText_; }
	COLORREF GetPanelCurTabBack() const { return crPanelCurTabBack_; }
	HBRUSH GetPanelBackBrush() const { return hbrPanelBack_; }
	HBRUSH GetPanelCurTabBackBrush() const { return hbrPanelCurTabBack_; }
	bool IsDark() const;
private:
	COLORREF crPanelText_;
	COLORREF crPanelBack_;
	COLORREF crPanelCurTabText_;
	COLORREF crPanelCurTabBack_;
	HBRUSH hbrPanelBack_;
	HBRUSH hbrPanelCurTabBack_;
	bool bDelaySetColor_;
};

// プラグインクラス
class CNicoJK : public TVTest::CTVTestPlugin
{
public:
	// リストボックスのログ表示の最大数
	static const int COMMENT_TRIMEND = 1000;
	// リストボックスのログ表示の最小描画間隔
	static const int COMMENT_REDRAW_INTERVAL = 250;
	// 表示できるコメントの最大文字数(超えると単なる空コメントとして表示される)
	static const int CHAT_TEXT_MAX = 2048;
	// 勢いリストを更新する間隔(あんまり短くしちゃダメ!)
	static const int UPDATE_FORCE_INTERVAL = 20000;
	// コメントサーバ切断をチェックして再接続する間隔(あんまり短くしちゃダメ!)
	static const int JK_WATCHDOG_INTERVAL = 20000;
	// チャンネル変更などでコメントサーバ切断してから再接続するまでの猶予
	static const int JK_WATCHDOG_RECONNEC_DELAY = 3000;
	// ログファイルフォルダの更新をチェックする間隔
	static const int READ_LOG_FOLDER_INTERVAL = 3000;
	// チャンネル変更などの後に適当な実況IDのチェックを行うまでの猶予
	static const int SETUP_CURJK_DELAY = 3000;
	// 投稿できる最大コメント文字数(たぶん安易に変更しないほうがいい)
	static const int POST_COMMENT_MAX = 76;
	// 連投制限(短いと規制されるとのウワサ)
	static const int POST_COMMENT_INTERVAL = 2000;
	// CTVTestPlugin
	CNicoJK();
	bool GetPluginInfo(TVTest::PluginInfo *pInfo);
	bool Initialize();
	bool Finalize();
private:
	struct SETTINGS {
		int hideForceWindow;
		int forceFontSize;
		TCHAR forceFontName[LF_FACESIZE];
		int timerInterval;
		int halfSkipThreshold;
		int commentLineMargin;
		int commentFontOutline;
		int commentSize;
		int commentSizeMin;
		int commentSizeMax;
		TCHAR commentFontName[LF_FACESIZE];
		TCHAR commentFontNameMulti[LF_FACESIZE];
		TCHAR commentFontNameEmoji[LF_FACESIZE];
		bool bCommentFontBold;
		bool bCommentFontAntiAlias;
		int commentDuration;
		int commentDrawLineCount;
		int commentShareMode;
		int logfileMode;
		bool bCheckProcessRecording;
		tstring logfileDrivers;
		tstring nonTunerDrivers;
		tstring logfileFolder;
		tstring execGetCookie;
		tstring execGetV10Key;
		std::string channelsUri;
		std::string channelsWsUri;
		std::string refugeUri;
		bool bDropForwardedComment;
		bool bRefugeMixing;
		bool bPostToRefuge;
		COLORREF crNicoEditBox;
		COLORREF crRefugeEditBox;
		COLORREF crNicoMarker;
		COLORREF crRefugeMarker;
		COLORREF crNicoLightShadow;
		COLORREF crRefugeLightShadow;
		COLORREF crNicoDarkShadow;
		COLORREF crRefugeDarkShadow;
		bool bAnonymity;
		bool bUseOsdCompositor;
		bool bUseTexture;
		bool bUseDrawingThread;
		bool bSetChannel;
		int maxAutoReplace;
		tstring abone;
		int dropLogfileMode;
		int defaultPlaybackDelay;
		int forwardList[26];
		RECT rcForce;
		int forceOpacity;
		int commentOpacity;
		int headerMask;
		bool bSetRelative;
		bool bUsePanel;
	};
	struct FORCE_ELEM {
		int first; // jkID
		int force;
		bool bFixedName;
		tstring name;
		std::string chatStreamID;
		std::string refugeChatStreamID;
		bool bHasEpgInfo = false;
		WORD networkID = 0;
		WORD transportStreamID = 0;
		WORD serviceID = 0;
		tstring eventName;
		ULONGLONG eventNameUpdateTick = 0;
	};
	enum LOG_ELEM_TYPE {
		LOG_ELEM_TYPE_DEFAULT,
		LOG_ELEM_TYPE_HIDE,
		LOG_ELEM_TYPE_REFUGE,
		LOG_ELEM_TYPE_REFUGE_HIDE,
		LOG_ELEM_TYPE_MESSAGE,
	};
	struct LOG_ELEM {
		ULONGLONG id;
		SYSTEMTIME st;
		LOG_ELEM_TYPE type;
		int no;
		COLORREF cr;
		TCHAR marker[28];
		bool bAbone;
		tstring text;
	};
	struct RPL_ELEM {
		int key;
		tstring section;
		tstring comment;
		tstring pattern;
		std::regex re;
		std::string fmt;
		bool IsEnabled() const { return !pattern.empty() && TEXT('a') <= pattern[0] && pattern[0] <= TEXT('z'); }
		void SetEnabled(bool b);
		bool SetPattern(LPCTSTR patt);
	};
	struct LOGFILE_CONTEXT {
		int jkID;
		DWORD tick;
		HANDLE hFile;
		HANDLE hLockfile;
		std::string buf;
	};
	bool TogglePlugin(bool bEnabled);
	void TogglePanelPopup();
	void ToggleStreamCallback(bool bSet);
	void SyncThread();
	void CheckRecordingThread(DWORD processID);
	void LoadFromIni();
	void SaveToIni();
	void LoadForceListFromIni(const tstring &logfileFolder);
	void UpdateForceListEpgInfo();
	void ResetForceListEpgInfo();
	void UpdateForceElemEventName(FORCE_ELEM *pElem, ULONGLONG nowTick);
	void LoadRplListFromIni(LPCTSTR section, std::vector<RPL_ELEM> *pRplList);
	void SaveRplListToIni(LPCTSTR section, const std::vector<RPL_ELEM> &rplList, bool bClearSection = true);
	HWND GetFullscreenWindow();
	HWND FindVideoContainer();
	DWORD GetCurrentNetworkServiceID();
	bool GetChannelNetworkServiceID(int tuningSpace, int channelIndex, DWORD *pNtsID);
	LONGLONG GetCurrentTot();
	bool IsMatchDriverName(LPCTSTR drivers);
	void WriteToLogfile(LOGFILE_CONTEXT &ctx, int jkID, const char *text = nullptr);
	bool ReadFromLogfile(int jkID, const char **text = nullptr, unsigned int tmToRead = 0);
	static LRESULT CALLBACK EventCallback(UINT Event, LPARAM lParam1, LPARAM lParam2, void *pClientData);
	static BOOL CALLBACK WindowMsgCallback(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT *pResult, void *pUserData);
	bool ProcessChatTag(const char *tag, bool bShow = true, int showDelay = 0, bool *pbRefuge = nullptr);
	void OutputMessageLog(LPCTSTR text);
	void ProcessLocalPost(LPCTSTR comm);
	bool BuildUserNGPattern(LPCTSTR marker, RPL_ELEM *pElem, tstring *pOldPattern);
	int FindLogListIndexByID(ULONGLONG id) const;
	int GetLogListNGState(int index);
	void ToggleLogListNG(int index);
	void RestorePopupWindowOpacity(HWND hwnd);
	void RestorePopupWindowState(HWND hwnd);
	void UpdateWindowTheme(HWND hwnd = nullptr);
	void ShowLocalCommandHelp();
	void ShowNicoLoginWindow();
	void UpdateNicoLoginWindowState(LPCTSTR status = nullptr);
	void RequestJkcnslLoginSettings(bool bAfterLogin = false);
	bool SendJkcnslCacheServerUrl(LPCTSTR url);
	bool StartJkcnslLogin();
	bool LogoutJkcnsl();
	bool CancelJkcnslLogin();
	void CloseLoginHelperWait();
	void OnLoginHelperExit();
	static VOID CALLBACK LoginHelperWaitCallback(PVOID lpParameter, BOOLEAN timerOrWaitFired);
	void ProcessJkcnslLoginRecv();
	void ProcessJkcnslLoginSettingsRecv();
	static LRESULT CALLBACK PanelWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK PanelPopupWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK ForceWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK HelpWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK LoginWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK LoginButtonSubclassProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);
	bool CreateForceWindowItems(HWND hwnd);
	void SetOpacity(HWND hwnd, int opacityOrToggle);
	void ChannelWsThreadFunc(HWND hwndForce, std::string wsUri);
	LRESULT ForceWindowProcMain(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	std::wstring LogElemToJson(const LOG_ELEM& e) const;
	void SendLogWV2Update(int trimCount, int newCount);
	void SendLogWV2Reload();
	void ApplyLogWV2Theme();
	void SendLogWV2AboneUpdate(LPCTSTR marker, bool state);
	void SendForceListWV2Update();
	static BOOL CALLBACK StreamCallback(BYTE *pData, void *pClientData);

	// 設定ファイルの名前
	tstring iniFileName_;
	SETTINGS s_;
	std::vector<NETWORK_SERVICE_ID_ELEM> ntsIDList_;
	std::vector<RPL_ELEM> rplList_;
	char cookie_[2048];
	bool bDragAcceptFiles_;
	bool bOleInitialized_;

	// 勢い窓
	HWND hPanel_;
	HWND hPanelPopup_;
	HWND hForce_;
	HWND hForceTooltip_;
	HWND hHelpWindow_;
	HWND hHelpEdit_;
	HWND hLoginWindow_;
	HWND hLoginState_;
	HWND hLoginStatus_;
	HWND hLoginCacheUrlEdit_;
	Microsoft::WRL::ComPtr<ICoreWebView2Controller> pLogWV2Controller_;
	Microsoft::WRL::ComPtr<ICoreWebView2>           pLogWV2_;
	EventRegistrationToken                          logWV2MsgToken_ = {};
	EventRegistrationToken                          logWV2NavToken_ = {};
	bool                                            logWV2Ready_    = false;
	// channels WebSocket (channelsWsUri)
	std::map<int, tstring>    programTitleMap_;
	std::thread               channelWsThread_;
	HANDLE                    hChannelWsQuit_      = nullptr;
	std::atomic<bool>         channelWsConnected_  {false};
	HFONT hForceFont_;
	bool bDisplayLogList_;
	std::vector<FORCE_ELEM> forceList_;
	std::list<LOG_ELEM> logList_;
	ULONGLONG nextLogID_ = 0;
	size_t logListDisplayedSize_;
	bool bPendingTimerUpdateList_;
	DWORD lastUpdateListTick_;
	CNicoJKPanelColor panelColor_;

	// コメント描画ウィンドウ
	CCommentWindow commentWindow_;
	DWORD forwardTick_;
	std::thread syncThread_;
	std::atomic_bool bQuitSyncThread_;
	std::atomic_bool bPendingTimerForward_;
	std::atomic_bool bHalfSkip_;
	bool bFlipFlop_;
	LONGLONG forwardOffset_;
	LONGLONG forwardOffsetDelta_;

	// 通信用
	CJKStream channelStream_;
	CJKStream jkStream_;
	CJKStream loginStream_;
	CJKStream loginSettingsStream_;
	CJKTransfer jkTransfer_;
	std::vector<char> channelBuf_;
	std::vector<char> jkBuf_;
	std::vector<char> loginBuf_;
	std::vector<char> loginSettingsBuf_;
	// jkcnslにセッションクッキーが保存されているか (Sの応答から判定)
	bool loginHasCookie_;
	// 起動中のJkcnslLoginWindow.exeとその終了待ち
	HANDLE hLoginHelperProcess_;
	HANDLE hLoginHelperWait_;
	int loginState_;
	int loginSettingsState_;
	int currentJKToGet_;
	int currentJK_;
	int currentJKChatCount_;
	int currentJKForceByChatCount_;
	DWORD currentJKForceByChatCountTick_;
	DWORD lastPostTick_;
	TCHAR lastPostComm_[POST_COMMENT_MAX];
	bool bPostToRefuge_;
	bool bPostToRefugeInverted_;

	// 過去ログ関係
	std::atomic_bool bRecording_;
	std::thread checkRecordingThread_;
	CAutoResetEvent quitCheckRecordingEvent_;
	bool bUsingLogfileDriver_;
	bool bSetStreamCallback_;
	bool bResyncComment_;
	bool bNicoReceivingPastChat_;
	bool bRefugeReceivingPastChat_;
	LOGFILE_CONTEXT logfileCtx_;
	CLogReader logReader_;
	LONGLONG llftTot_;
	LONGLONG llftTotLast_;
	LONGLONG llftTotPending_;
	DWORD totTick_;
	DWORD totTickLast_;
	DWORD totTickPending_;
	DWORD totPcr_;
	DWORD pcr_;
	DWORD pcrTick_;
	int pcrPid_;
	int pcrPids_[8];
	int pcrPidCounts_[8];
	std::recursive_mutex streamLock_;

	// 指定ファイル再生
	bool bSpecFile_;
	tstring tmpSpecFileName_;
	tstring dropFileName_;
	int dropFileTimeout_;

	// WebView2 D&D
	HWND hLogWV2ContentHwnd_ = nullptr;  // RegisterDragDrop 対象の WebView2 内部 HWND
};
