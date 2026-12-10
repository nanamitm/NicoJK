// CTextFileReader と CLogReader のテスト
// 作業ディレクトリに入力ファイルを作り、読み込み結果を期待値と比べる。
// 失敗した項目があれば終了コード1を返す。
#include "../ToolsCommon.h"
#include "../LogReader.h"
#include "../zlib1/zlib.h"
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

void WriteBinary(LPCTSTR path, const std::string &data)
{
#ifdef _WIN32
	FILE *fp = nullptr;
	if (_tfopen_s(&fp, path, TEXT("wb")) != 0) {
		fp = nullptr;
	}
#else
	FILE *fp = fopen(path, "wb");
#endif
	if (fp) {
		fwrite(data.data(), 1, data.size(), fp);
		fclose(fp);
	}
}

void RemoveFile(LPCTSTR path)
{
#ifdef _WIN32
	_tremove(path);
#else
	remove(path);
#endif
}

// ReadLine()で読める行をすべて読む
std::vector<std::string> ReadAllLines(CTextFileReader &reader, size_t textMax = 4096)
{
	std::vector<std::string> lines;
	std::vector<char> text(textMax);
	while (reader.ReadLine(text.data(), textMax)) {
		lines.push_back(text.data());
	}
	return lines;
}

void PutLE(std::string &s, unsigned int v, int bytes)
{
	for (int i = 0; i < bytes; ++i) {
		s += static_cast<char>((v >> (i * 8)) & 0xFF);
	}
}

// 無圧縮(stored)のエントリを1つだけ持つZIPを作る
std::string MakeStoredZip(const std::string &name, const std::string &data)
{
	unsigned int crc = static_cast<unsigned int>(crc32(0, reinterpret_cast<const Bytef *>(data.data()), static_cast<uInt>(data.size())));
	unsigned int size = static_cast<unsigned int>(data.size());
	unsigned int nameLen = static_cast<unsigned int>(name.size());
	std::string z;
	// ローカルファイルヘッダ
	PutLE(z, 0x04034b50, 4);
	PutLE(z, 20, 2); // version needed
	PutLE(z, 0, 2);  // flags
	PutLE(z, 0, 2);  // method = stored
	PutLE(z, 0, 2);  // time
	PutLE(z, 0x21, 2); // date (1980-01-01)
	PutLE(z, crc, 4);
	PutLE(z, size, 4);
	PutLE(z, size, 4);
	PutLE(z, nameLen, 2);
	PutLE(z, 0, 2);
	z += name;
	z += data;
	// セントラルディレクトリ
	unsigned int cdOffset = static_cast<unsigned int>(z.size());
	PutLE(z, 0x02014b50, 4);
	PutLE(z, 20, 2); // version made by
	PutLE(z, 20, 2); // version needed
	PutLE(z, 0, 2);
	PutLE(z, 0, 2);
	PutLE(z, 0, 2);
	PutLE(z, 0x21, 2);
	PutLE(z, crc, 4);
	PutLE(z, size, 4);
	PutLE(z, size, 4);
	PutLE(z, nameLen, 2);
	PutLE(z, 0, 2); // extra
	PutLE(z, 0, 2); // comment
	PutLE(z, 0, 2); // disk
	PutLE(z, 0, 2); // internal attr
	PutLE(z, 0, 4); // external attr
	PutLE(z, 0, 4); // local header offset
	z += name;
	unsigned int cdSize = static_cast<unsigned int>(z.size()) - cdOffset;
	// 終端レコード
	PutLE(z, 0x06054b50, 4);
	PutLE(z, 0, 2);
	PutLE(z, 0, 2);
	PutLE(z, 1, 2);
	PutLE(z, 1, 2);
	PutLE(z, cdSize, 4);
	PutLE(z, cdOffset, 4);
	PutLE(z, 0, 2);
	return z;
}

void TestReadLineBasic()
{
	const char *name = "text-readline";
	LPCTSTR path = TEXT("reader_test_basic.txt");
	// LF / CRLF / 空行 / 末尾改行なし
	WriteBinary(path, "first\nsecond\r\n\nlast");
	CTextFileReader reader;
	Check(reader.Open(path), name, "opens the file");
	char text[64];
	Check(reader.ReadLine(text, sizeof(text)) == 6 && std::string(text) == "first", name, "returns length+1 and strips LF");
	Check(reader.ReadLine(text, sizeof(text)) == 7 && std::string(text) == "second", name, "strips CRLF");
	Check(reader.ReadLine(text, sizeof(text)) == 1 && text[0] == '\0', name, "reads an empty line");
	Check(reader.ReadLine(text, sizeof(text)) == 5 && std::string(text) == "last", name, "reads the last line without newline");
	Check(reader.ReadLine(text, sizeof(text)) == 0, name, "returns 0 at EOF");
	reader.ResetPointer();
	Check(reader.ReadLine(text, sizeof(text)) == 6 && std::string(text) == "first", name, "ResetPointer() rewinds to the first line");
	reader.Close();
	Check(!reader.IsOpen(), name, "Close() closes the file");
	RemoveFile(path);
}

void TestReadLineAcrossBuffer()
{
	const char *name = "text-buffer-boundary";
	LPCTSTR path = TEXT("reader_test_boundary.txt");
	// 内部バッファ(BUF_SIZE)を何度も跨ぐ長さの行を並べる
	std::vector<std::string> expected;
	std::string data;
	for (int i = 0; i < 200; ++i) {
		std::string line = std::to_string(i) + ":" + std::string(37 + (i * 53) % 300, static_cast<char>('a' + i % 26));
		expected.push_back(line);
		data += line + (i % 2 ? "\r\n" : "\n");
	}
	// BUF_SIZEより長い行
	std::string longLine(CTextFileReader::BUF_SIZE * 3 + 7, 'L');
	expected.push_back(longLine);
	data += longLine + "\n";
	expected.push_back("tail");
	data += "tail\n";
	WriteBinary(path, data);
	CTextFileReader reader;
	reader.Open(path);
	Check(ReadAllLines(reader) == expected, name, "reads every line intact across internal buffer refills");
	RemoveFile(path);
}

void TestReadLineTruncate()
{
	const char *name = "text-truncate";
	LPCTSTR path = TEXT("reader_test_truncate.txt");
	WriteBinary(path, std::string(1000, 'x') + "\nnext\n");
	CTextFileReader reader;
	reader.Open(path);
	char text[11];
	Check(reader.ReadLine(text, sizeof(text)) == 11 && std::string(text) == std::string(10, 'x'), name, "cuts a line at textMax-1 bytes");
	Check(reader.ReadLine(text, sizeof(text)) == 5 && std::string(text) == "next", name, "skips the rest of the cut line");
	RemoveFile(path);
}

void TestReadLastLine()
{
	const char *name = "text-readlastline";
	LPCTSTR path = TEXT("reader_test_last.txt");
	WriteBinary(path, "one\r\ntwo\r\nthree\r\n");
	CTextFileReader reader;
	reader.Open(path);
	char text[64];
	Check(reader.ReadLastLine(text, sizeof(text)) == 6 && std::string(text) == "three", name, "returns the last line without CRLF");
	Check(reader.ReadLine(text, sizeof(text)) && std::string(text) == "one", name, "rewinds to the first line afterwards");
	// 末尾からtextMax-1バイト("hree\r\n")を読んで改行を除く
	char small[7];
	Check(reader.ReadLastLine(small, sizeof(small)) == 5 && std::string(small) == "hree", name, "cuts the head side when the line does not fit");
	RemoveFile(path);
}

void TestSeekTell()
{
	const char *name = "text-seek";
	LPCTSTR path = TEXT("reader_test_seek.txt");
	WriteBinary(path, std::string(999, 'a') + "\n");
	CTextFileReader reader;
	reader.Open(path);
	Check(reader.Tell() == 0, name, "Tell() is 0 after Open()");
	Check(reader.Seek(2) == 500 && reader.Tell() == 500, name, "Seek(2) moves by half of the file size");
	Check(reader.Seek(4) == 250 && reader.Tell() == 750, name, "Seek(4) moves by a quarter from the current position");
	Check(reader.Seek(-1) == -750 && reader.Tell() == 0, name, "Seek() clamps at the beginning of the file");
	Check(reader.Seek(1) == 1000 && reader.Tell() == 1000, name, "Seek() clamps at the end of the file");
	char text[8];
	Check(reader.ReadLine(text, sizeof(text)) == 0, name, "nothing to read at the end");
	RemoveFile(path);
}

void TestZippedFile()
{
	const char *name = "text-zip";
	LPCTSTR path = TEXT("reader_test.zip");
	WriteBinary(path, MakeStoredZip("1600000000.txt", "alpha\r\nbeta\r\ngamma\r\n"));
	CTextFileReader reader;
	Check(reader.OpenZippedFile(path, "1600000000.txt"), name, "opens an entry in a zip archive");
	Check(ReadAllLines(reader) == std::vector<std::string>({"alpha", "beta", "gamma"}), name, "reads lines from the entry");
	reader.ResetPointer();
	char text[16];
	Check(reader.ReadLine(text, sizeof(text)) && std::string(text) == "alpha", name, "ResetPointer() reopens the entry");
	Check(reader.Seek(2) == 0, name, "Seek() is not supported for zipped files");
	Check(!reader.OpenZippedFile(path, "missing.txt"), name, "fails for a missing entry");
	RemoveFile(path);
}

void TestGetChatDate()
{
	const char *name = "log-getchatdate";
	unsigned int tm = 0;
	Check(CLogReader::GetChatDate(&tm, "<chat thread=\"1\" date=\"1600000123\" no=\"1\">x</chat>") && tm == 1600000123, name, "parses the date attribute");
	Check(!CLogReader::GetChatDate(&tm, "<chat_result status=\"0\"/>"), name, "rejects a non-chat tag");
	Check(!CLogReader::GetChatDate(&tm, " <chat thread=\"1\" date=\"1\">x</chat>"), name, "requires the tag at the beginning of the line");
}

const unsigned int LOG_T0 = 1600000000;
const int LOG_LINES = 5000;

std::string LogLine(unsigned int date)
{
	// 1行あたり約100バイト。二分探索が働くようファイルを数百KBにする
	return "<chat thread=\"1\" no=\"" + std::to_string(date - LOG_T0) + "\" vpos=\"0\" date=\"" + std::to_string(date) +
	       "\" user_id=\"user\">" + std::string(40, 'c') + "</chat>";
}

// tmOpenで開いた後、tmReadまでに読める行の日時を返す
std::vector<unsigned int> ReadLog(LPCTSTR path, unsigned int tmOpen, unsigned int tmRead, bool *pbOpened)
{
	CLogReader reader;
	reader.SetJK0LogfilePath(path);
	const char *text = nullptr;
	std::vector<unsigned int> dates;
	reader.Read(0, nullptr, &text, tmOpen);
	*pbOpened = reader.IsOpen();
	while (reader.Read(0, nullptr, &text, tmRead)) {
		unsigned int tm;
		if (CLogReader::GetChatDate(&tm, text)) {
			dates.push_back(tm);
		}
	}
	return dates;
}

std::vector<unsigned int> Range(unsigned int first, unsigned int last)
{
	std::vector<unsigned int> r;
	for (unsigned int tm = first; tm <= last; ++tm) {
		r.push_back(tm);
	}
	return r;
}

void TestLogReaderSeek()
{
	const char *name = "log-read";
	LPCTSTR path = TEXT("reader_test_log.txt");
	std::string data;
	for (int i = 0; i < LOG_LINES; ++i) {
		data += LogLine(LOG_T0 + i) + "\r\n";
	}
	WriteBinary(path, data);
	const unsigned int tLast = LOG_T0 + LOG_LINES - 1;
	bool bOpened;
	Check(ReadLog(path, LOG_T0 - 100, LOG_T0 + 2, &bOpened) == Range(LOG_T0, LOG_T0 + 2) && bOpened,
	      name, "reads from the first line when the time is before the log");
	Check(ReadLog(path, LOG_T0 + 5, LOG_T0 + 8, &bOpened) == Range(LOG_T0 + 6, LOG_T0 + 8),
	      name, "starts right after the time near the beginning");
	Check(ReadLog(path, LOG_T0 + 2500, LOG_T0 + 2503, &bOpened) == Range(LOG_T0 + 2501, LOG_T0 + 2503),
	      name, "seeks to the middle of a large log");
	Check(ReadLog(path, tLast - 10, tLast + 100, &bOpened) == Range(tLast - 9, tLast),
	      name, "seeks near the end and stops at the last line");
	Check(ReadLog(path, tLast + 10, tLast + 20, &bOpened).empty() && !bOpened,
	      name, "does not open the log when the time is after the last line");
	RemoveFile(path);
}
}

int main()
{
	TestReadLineBasic();
	TestReadLineAcrossBuffer();
	TestReadLineTruncate();
	TestReadLastLine();
	TestSeekTell();
	TestZippedFile();
	TestGetChatDate();
	TestLogReaderSeek();
	if (g_failures) {
		printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
