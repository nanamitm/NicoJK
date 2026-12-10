CFLAGS := -O2 $(CFLAGS)
CXXFLAGS := -std=c++11 -Wall -Wextra -pedantic-errors -O2 $(CXXFLAGS)

TESTS = importlog_test reader_test jktask_test

all: $(TESTS)
importlog_test: importlog_test.cpp ../ImportLogUtil.cpp $(wildcard ../*.h)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(LDFLAGS) $(TARGET_ARCH) -o $@ $(filter-out %.h, $^)
reader_test: reader_test.cpp ../LogReader.cpp ../TextFileReader.cpp $(wildcard ../*.h) zlib1__adler32.o zlib1__crc32.o zlib1__inffast.o zlib1__inflate.o zlib1__inftrees.o zlib1__ioapi.o zlib1__unzip.o zlib1__zutil.o
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(LDFLAGS) $(TARGET_ARCH) -o $@ $(filter-out %.h, $^)
# jktask は Unix 専用。ログ出力先はテスト用ディレクトリに差し替える
jktask_test: jktask_test.cpp ../jktask/jktask.cpp ../JKStream.cpp ../JKTransfer.cpp $(wildcard ../*.h)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -DNICOJK_LOG_DIR=\"jktask_test_log\" $(LDFLAGS) $(TARGET_ARCH) -o $@ jktask_test.cpp ../JKStream.cpp ../JKTransfer.cpp
zlib1__%.o: ../zlib1/%.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $(TARGET_ARCH) -c -o $@ $<
check: $(TESTS)
	./importlog_test
	./reader_test
	./jktask_test
clean:
	$(RM) $(TESTS) zlib1__*.o

.PHONY: all check clean
