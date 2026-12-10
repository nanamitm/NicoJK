// ImportLogUtil (ImportLogfile) のテスト
// 作業ディレクトリに入力ファイルを作り、変換結果を期待値と比べる。
// 失敗した項目があれば終了コード1を返す。
#include "../ToolsCommon.h"
#include "../ImportLogUtil.h"
#include <stdio.h>
#include <string>
#include <vector>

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

FILE *OpenFile(LPCTSTR path, const char *mode)
{
#ifdef _WIN32
	FILE *fp = nullptr;
	return _tfopen_s(&fp, path, mode[0] == 'r' ? TEXT("rb") : TEXT("wb")) == 0 ? fp : nullptr;
#else
	return fopen(path, mode);
#endif
}

void WriteBinary(LPCTSTR path, const std::string &data)
{
	FILE *fp = OpenFile(path, "wb");
	if (fp) {
		fwrite(data.data(), 1, data.size(), fp);
		fclose(fp);
	}
}

std::string ReadBinary(LPCTSTR path)
{
	std::string r;
	FILE *fp = OpenFile(path, "rb");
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

struct RESULT {
	bool bRet;
	std::vector<unsigned int> tms;
	std::string output;
};

// srcPathを変換する。コールバックではtmにshiftを加えて、出力に反映されることも確かめる
RESULT Import(LPCTSTR srcPath, unsigned int shift)
{
	static const TCHAR outPath[] = TEXT("importlog_test_out.tmp");
	RESULT r;
	FILE *fpOut = OpenFile(outPath, "wb");
	r.bRet = ImportLogfile(srcPath, [&](unsigned int &tm) -> FILE * {
		r.tms.push_back(tm);
		tm += shift;
		return fpOut;
	});
	if (fpOut) {
		fclose(fpOut);
	}
	r.output = ReadBinary(outPath);
	remove("importlog_test_out.tmp");
	return r;
}

std::string Chat(unsigned int date, const std::string &body)
{
	return "<chat thread=\"1\" no=\"1\" date=\"" + std::to_string(date) + "\" user_id=\"u\">" + body + "</chat>";
}

void TestTxtBasic()
{
	const char *name = "txt-basic";
	LPCTSTR path = TEXT("importlog_test_basic.txt");
	// CRLF / LF / 非chat行 / 末尾改行なし の行を混ぜる
	WriteBinary(path, Chat(1700000001, "a") + "\r\n" +
	                  "not a chat line\n" +
	                  Chat(1700000002, "b") + "\n" +
	                  Chat(1700000003, "c"));
	RESULT r = Import(path, 100);
	Check(r.bRet, name, "returns true");
	Check(r.tms == std::vector<unsigned int>({1700000001, 1700000002, 1700000003}), name, "reads 3 chat tags including the last line without newline");
	Check(r.output == Chat(1700000101, "a") + "\r\n" + Chat(1700000102, "b") + "\r\n" + Chat(1700000103, "c") + "\r\n",
	      name, "writes shifted dates with CRLF line endings");
	remove("importlog_test_basic.txt");
}

void TestTxtLongLine()
{
	const char *name = "txt-long-line";
	LPCTSTR path = TEXT("importlog_test_long.txt");
	// 読み込みバッファ(8KB)に収まらない行は、途中で切れたタグを書き出さずに読み飛ばす
	WriteBinary(path, Chat(1700000001, "a") + "\n" +
	                  Chat(1700000002, std::string(9000, 'x')) + "\n" +
	                  Chat(1700000003, "c") + "\n");
	RESULT r = Import(path, 0);
	Check(r.tms == std::vector<unsigned int>({1700000001, 1700000003}), name, "skips the line longer than the buffer");
	Check(r.output == Chat(1700000001, "a") + "\r\n" + Chat(1700000003, "c") + "\r\n", name, "writes no truncated tag");
	remove("importlog_test_long.txt");
}

void TestTxtNoChat()
{
	const char *name = "txt-no-chat";
	LPCTSTR path = TEXT("importlog_test_nochat.txt");
	WriteBinary(path, "hello\nworld\n");
	RESULT r = Import(path, 0);
	Check(!r.bRet, name, "returns false when no chat tag is found");
	remove("importlog_test_nochat.txt");
}

void TestXmlBasic()
{
	const char *name = "xml-basic";
	LPCTSTR path = TEXT("importlog_test_basic.xml");
	// 宣言と同じ行のタグ、複数行にまたがるタグ、空要素タグ
	WriteBinary(path, "<?xml version=\"1.0\" encoding=\"UTF-8\"?><packet>" + Chat(1700000010, "a") + "\n" +
	                  Chat(1700000011, "multi\nline") + "\n" +
	                  "<chat thread=\"1\" date=\"1700000012\" /></packet>\n");
	RESULT r = Import(path, 5);
	Check(r.bRet, name, "returns true");
	Check(r.tms == std::vector<unsigned int>({1700000010, 1700000011, 1700000012}), name, "reads 3 chat tags");
	Check(r.output == Chat(1700000015, "a") + "\r\n" +
	                  Chat(1700000016, "multi&#10;line") + "\r\n" +
	                  "<chat thread=\"1\" date=\"1700000017\" />\r\n",
	      name, "escapes newlines in a tag and writes CRLF");
	remove("importlog_test_basic.xml");
}

void TestXmlChunkBoundary()
{
	const char *name = "xml-chunk-boundary";
	LPCTSTR path = TEXT("importlog_test_boundary.xml");
	// 8KBの読み込みバッファがchatタグの途中で一杯になっても、そのタグを失わない
	std::string longChat = Chat(1700000020, std::string(300, 'z'));
	WriteBinary(path, "<?xml version=\"1.0\"?>\n" + std::string(8000, 'y') + longChat + "\n" +
	                  Chat(1700000021, "next") + "\n");
	RESULT r = Import(path, 0);
	Check(r.tms == std::vector<unsigned int>({1700000020, 1700000021}), name, "keeps the tag split at the buffer boundary");
	Check(r.output == longChat + "\r\n" + Chat(1700000021, "next") + "\r\n", name, "writes the split tag intact");
	remove("importlog_test_boundary.xml");
}

void TestJkl()
{
	const char *name = "jkl";
	LPCTSTR path = TEXT("importlog_test.jkl");
	// ヘッダの後の空行以降、NUL区切りでchatタグが並ぶ。タグ内の改行は数値文字参照になる
	std::string data = "<JikkyoRec>\r\n\r\n" + Chat(1700000030, "j1");
	data += '\0';
	data += Chat(1700000031, "j2\r\nx");
	data += '\0';
	WriteBinary(path, data);
	RESULT r = Import(path, 0);
	Check(r.bRet, name, "returns true");
	Check(r.tms == std::vector<unsigned int>({1700000030, 1700000031}), name, "reads 2 chat tags");
	Check(r.output == Chat(1700000030, "j1") + "\r\n" + Chat(1700000031, "j2&#13;&#10;x") + "\r\n", name, "escapes CR/LF in a tag");
	remove("importlog_test.jkl");
}
}

int main()
{
	TestTxtBasic();
	TestTxtLongLine();
	TestTxtNoChat();
	TestXmlBasic();
	TestXmlChunkBoundary();
	TestJkl();
	if (g_failures) {
		printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
