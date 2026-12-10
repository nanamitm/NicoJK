// jktask の補助関数のテスト (Unix専用)
// jktask.cpp の関数は無名名前空間にあるため、main を改名してソースごと取り込む。
// ログ出力先 NICOJK_LOG_DIR は Makefile でテスト用ディレクトリに差し替える。
// 失敗した項目があれば終了コード1を返す。
#define main jktask_main
#include "../jktask/jktask.cpp"
#undef main

#include <stdio.h>
#include <atomic>
#include <chrono>
#include <string>
#include <thread>

namespace
{
int g_failures = 0;

void Check(bool cond, const char *name, const char *what)
{
	if (cond) {
		printf("ok   %s: %s\n", name, what);
	} else {
		printf("FAIL %s: %s\n", name, what);
		++g_failures;
	}
}

void WriteBinary(const char *path, const std::string &data)
{
	FILE *fp = fopen(path, "wb");
	if (fp) {
		fwrite(data.data(), 1, data.size(), fp);
		fclose(fp);
	}
}

std::string ReadBinary(const char *path)
{
	std::string r;
	FILE *fp = fopen(path, "rb");
	if (fp) {
		char buf[4096];
		size_t n;
		while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) {
			r.append(buf, n);
		}
		fclose(fp);
	}
	return r;
}

bool FileExists(const char *path)
{
	struct stat st;
	return stat(path, &st) == 0;
}

void PutLE(std::vector<unsigned char> &v, size_t pos, DWORD x)
{
	v[pos] = static_cast<unsigned char>(x);
	v[pos + 1] = static_cast<unsigned char>(x >> 8);
	v[pos + 2] = static_cast<unsigned char>(x >> 16);
	v[pos + 3] = static_cast<unsigned char>(x >> 24);
}

// TUNER_PROCESS_STATUS_INFO 1件(52バイト)を追加する
void AddTunerElem(std::vector<unsigned char> &v, DWORD elemSize, int processID, int nid, int tsid, bool rec, bool epgCap)
{
	size_t pos = v.size();
	v.resize(pos + 52);
	PutLE(v, pos, elemSize);
	PutLE(v, pos + 8, static_cast<DWORD>(processID));
	PutLE(v, pos + 40, static_cast<DWORD>(nid));
	PutLE(v, pos + 44, static_cast<DWORD>(tsid));
	v[pos + 48] = rec ? 1 : 0;
	v[pos + 49] = epgCap ? 1 : 0;
}

// 先頭8バイト(全体サイズと件数)を書き込む
void SetTunerHeader(std::vector<unsigned char> &v, DWORD count)
{
	PutLE(v, 0, static_cast<DWORD>(v.size()));
	PutLE(v, 4, count);
}

void TestArrayToDWORD()
{
	const unsigned char a[] = {0x78, 0x56, 0x34, 0x12};
	const unsigned char b[] = {0xFF, 0xFF, 0xFF, 0xFF};
	Check(ArrayToDWORD(a) == 0x12345678, "array-to-dword", "reads little endian");
	Check(ArrayToDWORD(b) == 0xFFFFFFFF, "array-to-dword", "keeps the top bit unsigned");
}

void TestParseTunerStatus()
{
	const char *name = "tuner-status";
	std::vector<unsigned char> v(8);
	AddTunerElem(v, 52, 100, 0x7FE0, 0x7FE0, true, false);
	AddTunerElem(v, 52, 200, 4, 16625, false, false);
	AddTunerElem(v, 52, 300, 4, 16626, false, true);  // EPG取得中は除外
	AddTunerElem(v, 52, 400, 70000, 1, false, false); // nidが範囲外
	SetTunerHeader(v, 4);
	std::unordered_map<int, std::pair<DWORD, bool>> r;
	ParseTunerProcessStatusInfoList(v, r);
	Check(r.size() == 2, name, "skips EPG capturing and out-of-range entries");
	Check(r.count(100) && r[100].first == (0x7FE0u << 16 | 0x7FE0) && r[100].second, name, "reads nid/tsid and the recording flag");
	Check(r.count(200) && r[200].first == (4u << 16 | 16625) && !r[200].second, name, "reads a non-recording entry");

	// 要素サイズが52より大きい(拡張フィールドつき)場合は要素サイズ分進む
	std::vector<unsigned char> w(8);
	AddTunerElem(w, 60, 500, 1, 2, false, false);
	w.resize(w.size() + 8);
	AddTunerElem(w, 52, 600, 3, 4, false, false);
	SetTunerHeader(w, 2);
	r.clear();
	ParseTunerProcessStatusInfoList(w, r);
	Check(r.size() == 2 && r.count(500) && r.count(600), name, "advances by the element size field");
}

void TestParseTunerStatusMalformed()
{
	const char *name = "tuner-status-malformed";
	std::unordered_map<int, std::pair<DWORD, bool>> r;

	std::vector<unsigned char> shortData(4);
	ParseTunerProcessStatusInfoList(shortData, r);
	Check(r.empty(), name, "ignores data shorter than the header");

	// 全体サイズが8未満を主張する
	std::vector<unsigned char> tinyTotal(8);
	AddTunerElem(tinyTotal, 52, 1, 1, 1, false, false);
	SetTunerHeader(tinyTotal, 1);
	PutLE(tinyTotal, 0, 4);
	ParseTunerProcessStatusInfoList(tinyTotal, r);
	Check(r.empty(), name, "rejects a total size smaller than the header");

	// 全体サイズが実データより大きい
	std::vector<unsigned char> longTotal(8);
	AddTunerElem(longTotal, 52, 1, 1, 1, false, false);
	SetTunerHeader(longTotal, 1);
	PutLE(longTotal, 0, 1000);
	ParseTunerProcessStatusInfoList(longTotal, r);
	Check(r.empty(), name, "rejects a total size larger than the data");

	// 件数が実際より多い
	std::vector<unsigned char> manyCount(8);
	AddTunerElem(manyCount, 52, 7, 1, 1, false, false);
	SetTunerHeader(manyCount, 100);
	ParseTunerProcessStatusInfoList(manyCount, r);
	Check(r.size() == 1 && r.count(7), name, "stops at the end of the data when the count is too large");

	// 要素サイズが残りを超える(32bitで足すと位置が先頭に巻き戻る値)
	std::vector<unsigned char> wrap(8);
	AddTunerElem(wrap, 0xFFFFFFF8, 9, 1, 1, false, false);
	SetTunerHeader(wrap, 2);
	r.clear();
	ParseTunerProcessStatusInfoList(wrap, r);
	Check(r.empty(), name, "rejects an element size beyond the data without wrapping around");

	// 要素サイズが52未満
	std::vector<unsigned char> smallElem(8);
	AddTunerElem(smallElem, 8, 9, 1, 1, false, false);
	SetTunerHeader(smallElem, 1);
	r.clear();
	ParseTunerProcessStatusInfoList(smallElem, r);
	Check(r.empty(), name, "rejects an element size smaller than 52");
}

void TestParseChSet5()
{
	const char *name = "chset5";
	std::unordered_map<DWORD, std::vector<int>> r;
	// サービス名\tネットワーク名\tONID\tTSID\tSID\t...
	ParseChSet5("NHK\tdigital\t32736\t32736\t1024\t1\t0\t1\t1\r\n"
	            "NHK2\tdigital\t32736\t32736\t1025\t1\t0\t1\t1\r\n"
	            "BS\tBS\t4\t16625\t101\t1\t0\t1\t1\r\n"
	            "broken line\r\n"
	            "too\tfew\t4\r\n"
	            "big\tnid\t70000\t1\t1\t1\r\n"
	            "last\tline\t6\t7\t8", r);
	Check(r.size() == 3, name, "skips broken and out-of-range lines");
	Check(r[32736u << 16 | 32736] == std::vector<int>({1024, 1025}), name, "groups services by nid/tsid");
	Check(r[4u << 16 | 16625] == std::vector<int>({101}), name, "reads a BS line");
	Check(r[6u << 16 | 7] == std::vector<int>({8}), name, "reads the last line without newline");
}

void TestIsRefugeChatTag()
{
	const char *name = "refuge";
	Check(IsRefugeChatTag("<chat thread=\"1\" date=\"1\" nx_jikkyo=\"1\">a</chat>"), name, "detects nx_jikkyo=\"1\"");
	Check(IsRefugeChatTag("<chat thread=\"1\" x_refuge=\"1\" date=\"1\">a</chat>"), name, "detects x_refuge=\"1\"");
	Check(!IsRefugeChatTag("<chat thread=\"1\" date=\"1\">a</chat>"), name, "rejects a tag without the attributes");
	Check(!IsRefugeChatTag("<chat thread=\"1\" date=\"1\" nx_jikkyo=\"0\">a</chat>"), name, "rejects nx_jikkyo with a value other than 1");
	// 本文中の文字列を属性と取り違えない
	Check(!IsRefugeChatTag("<chat thread=\"1\" date=\"1\">see x_refuge=\"1\"</chat>"), name, "ignores x_refuge=\"1\" in the comment text");
	Check(!IsRefugeChatTag("<chat thread=\"1\" date=\"1\">see nx_jikkyo=\"1\"</chat>"), name, "ignores nx_jikkyo=\"1\" in the comment text");
	// 属性名の一部が一致するだけのものは除く
	Check(!IsRefugeChatTag("<chat thread=\"1\" date=\"1\" my_x_refuge=\"1\">a</chat>"), name, "requires a space before the attribute name");
}

typedef std::map<int, std::unique_ptr<PER_TUNER_CONTEXT>> PER_TUNER_MAP;
typedef std::unordered_map<int, std::pair<DWORD, bool>> PROCESS_MAP;

// PerTunerThreadの代わりに、停止を要求されて*pbReleaseが真になったら停止済みにするだけのスレッドを立てる
void AddDummyTunerThread(std::recursive_mutex &workerLock, PER_TUNER_MAP &perTunerMap, int processID, bool bStop, std::atomic<bool> *pbRelease)
{
	PER_TUNER_CONTEXT &ctx = *perTunerMap.emplace(processID, std::unique_ptr<PER_TUNER_CONTEXT>(new PER_TUNER_CONTEXT())).first->second;
	ctx.bStop = bStop;
	ctx.bStopped = false;
	ctx.workerThread = std::thread([&workerLock, &ctx, pbRelease]() {
		for (;;) {
			{
				lock_recursive_mutex lock(workerLock);
				if (ctx.bStop && *pbRelease) {
					ctx.bStopped = true;
					return;
				}
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
	});
}

// 指定したプロセスIDのスレッドが回収されるまでStopAndReapTunerThreads()を繰り返す
bool ReapUntilRemoved(std::recursive_mutex &workerLock, PER_TUNER_MAP &perTunerMap, const PROCESS_MAP &processMap, int processID)
{
	for (int i = 0; i < 2000; ++i) {
		StopAndReapTunerThreads(workerLock, perTunerMap, processMap);
		if (!perTunerMap.count(processID)) {
			return true;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
	return false;
}

void TestStopAndReapTunerThreads()
{
	const char *name = "reap-tuner-threads";
	std::recursive_mutex workerLock;
	PER_TUNER_MAP perTunerMap;
	std::atomic<bool> released(true);
	std::atomic<bool> held(false);
	std::atomic<bool> reappearHeld(false);
	AddDummyTunerThread(workerLock, perTunerMap, 1, false, &released);  // 動作中のプロセス
	AddDummyTunerThread(workerLock, perTunerMap, 2, false, &held);      // 消えたプロセス(停止に時間がかかる)
	AddDummyTunerThread(workerLock, perTunerMap, 3, true, &reappearHeld); // 停止要求済みだが、同じPIDが再び現れた
	PROCESS_MAP processMap;
	processMap[1] = std::make_pair(0, false);
	processMap[3] = std::make_pair(0, false);

	StopAndReapTunerThreads(workerLock, perTunerMap, processMap);
	Check(perTunerMap.count(1) && !perTunerMap[1]->bStop, name, "keeps the thread of a running process");
	Check(perTunerMap.count(2) && perTunerMap[2]->bStop, name, "requests the thread of a vanished process to stop");
	Check(perTunerMap.count(2) && perTunerMap.count(3), name, "does not join threads that have not stopped yet");

	held = true;
	Check(ReapUntilRemoved(workerLock, perTunerMap, processMap, 2), name, "joins and removes the thread once it has stopped");
	reappearHeld = true;
	Check(ReapUntilRemoved(workerLock, perTunerMap, processMap, 3), name, "joins a stopping thread even if its process ID reappears");
	Check(perTunerMap.size() == 1 && perTunerMap.count(1) && !perTunerMap[1]->bStop, name, "leaves only the running process");

	processMap.clear();
	Check(ReapUntilRemoved(workerLock, perTunerMap, processMap, 1), name, "stops and removes all threads when no process is running");

	// 失敗時に残ったスレッドを片付ける(joinしないまま破棄すると異常終了するため)
	held = true;
	reappearHeld = true;
	for (auto &e : perTunerMap) {
		{
			lock_recursive_mutex lock(workerLock);
			e.second->bStop = true;
		}
		e.second->workerThread.join();
	}
}

void TestPrivateProfile()
{
	const char *name = "private-profile";
	const char *path = "jktask_test.ini";
	WriteBinary(path, "; comment\r\n"
	                  "[Other]\r\n"
	                  "logfileMode=9\r\n"
	                  "  [ setting ]\r\n"
	                  "[Setting]\r\n"
	                  "  LogFileMode  =  2  \r\n"
	                  "quoted=\"hello world\"\r\n"
	                  "single='x'\r\n"
	                  "empty=\r\n"
	                  "notnum=abc\n"
	                  "last=end");
	Check(GetPrivateProfileInt("Setting", "logfileMode", 0, path) == 2, name, "matches section and key case-insensitively and trims spaces");
	Check(GetPrivateProfileToString("Setting", "quoted", "", path) == "hello world", name, "strips double quotes");
	Check(GetPrivateProfileToString("Setting", "single", "", path) == "x", name, "strips single quotes");
	Check(GetPrivateProfileToString("Setting", "empty", "def", path).empty(), name, "returns an empty value as is");
	Check(GetPrivateProfileToString("Setting", "missing", "def", path) == "def", name, "returns the default for a missing key");
	Check(GetPrivateProfileInt("Setting", "notnum", 5, path) == 5, name, "returns the default for a non-numeric value");
	Check(GetPrivateProfileToString("Setting", "last", "", path) == "end", name, "reads the last line without newline");
	Check(GetPrivateProfileInt("Other", "logfileMode", 0, path) == 9, name, "reads another section");
	Check(GetPrivateProfileToString("Setting", "logfileMode", "def", "jktask_test_missing.ini") == "def", name, "returns the default for a missing file");
	remove(path);
}

void TestCreateLockfile()
{
	const char *name = "lockfile";
	const char *path = "jktask_test.lock";
	int fd = CreateLockfile(path);
	Check(fd >= 0, name, "creates and locks a file");
	Check(CreateLockfile(path) < 0, name, "fails while another descriptor holds the lock");
	close(fd);
	fd = CreateLockfile(path);
	Check(fd >= 0, name, "succeeds again after the lock is released");
	close(fd);
	remove(path);
}

void TestWriteToLogfile()
{
	const char *name = "logfile";
	mkdir(NICOJK_LOG_DIR, S_IRWXU);
	const std::string dir = std::string(NICOJK_LOG_DIR) + "/jk211";
	const std::string logPath = dir + "/1600000000.txt";
	const std::string lockPath = dir + "/lockfile";
	const char chat1[] = "<chat thread=\"1\" date=\"1600000000\">a</chat>";
	const char chat2[] = "<chat thread=\"1\" date=\"1600000001\">b</chat>";

	LOGFILE_CONTEXT ctx;
	ctx.jkID = -1;
	ctx.lockfile = -1;
	WriteToLogfile(ctx, 211, chat1, 0, true);
	Check(ctx.jkID < 0 && !FileExists(dir.c_str()), name, "does not write when logfileMode is 0");
	WriteToLogfile(ctx, 211, chat1, 1, false);
	Check(ctx.jkID < 0 && !FileExists(dir.c_str()), name, "does not write when logfileMode is 1 and not recording");

	WriteToLogfile(ctx, 211, chat1, 1, true);
	Check(ctx.jkID == 211 && FileExists(lockPath.c_str()), name, "opens a logfile named after the first chat date with a lockfile");
	WriteToLogfile(ctx, 211, chat2, 1, true);
	WriteToLogfile(ctx, -1);
	Check(ctx.jkID < 0 && !FileExists(lockPath.c_str()), name, "closes the logfile and removes the lockfile");

	std::string content = ReadBinary(logPath.c_str());
	std::string header = "<!-- jktask logfile from ";
	size_t headerEnd = content.find(" -->\r\n");
	Check(content.compare(0, header.size(), header) == 0 && headerEnd != std::string::npos, name, "writes a header line");
	Check(headerEnd != std::string::npos &&
	      content.substr(headerEnd + 6) == std::string(chat1) + "\r\n" + chat2 + "\r\n", name, "appends chat tags with CRLF");

	// date属性がなければ開かない
	WriteToLogfile(ctx, 211, "<chat thread=\"1\">nodate</chat>", 2, false);
	Check(ctx.jkID < 0, name, "does not open a logfile for a tag without date");

	remove(logPath.c_str());
	rmdir(dir.c_str());
	rmdir(NICOJK_LOG_DIR);
}
}

int main()
{
	TestArrayToDWORD();
	TestParseTunerStatus();
	TestParseTunerStatusMalformed();
	TestParseChSet5();
	TestIsRefugeChatTag();
	TestStopAndReapTunerThreads();
	TestPrivateProfile();
	TestCreateLockfile();
	TestWriteToLogfile();
	if (g_failures) {
		printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
