CFLAGS := -O2 $(CFLAGS)
CXXFLAGS := -std=c++11 -Wall -Wextra -pedantic-errors -O2 $(CXXFLAGS)

TESTS = importlog_test reader_test

all: $(TESTS)
importlog_test: importlog_test.cpp ../ImportLogUtil.cpp $(wildcard ../*.h)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(LDFLAGS) $(TARGET_ARCH) -o $@ $(filter-out %.h, $^)
reader_test: reader_test.cpp ../LogReader.cpp ../TextFileReader.cpp $(wildcard ../*.h) zlib1__adler32.o zlib1__crc32.o zlib1__inffast.o zlib1__inflate.o zlib1__inftrees.o zlib1__ioapi.o zlib1__unzip.o zlib1__zutil.o
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(LDFLAGS) $(TARGET_ARCH) -o $@ $(filter-out %.h, $^)
zlib1__%.o: ../zlib1/%.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $(TARGET_ARCH) -c -o $@ $<
check: $(TESTS)
	./importlog_test
	./reader_test
clean:
	$(RM) $(TESTS) zlib1__*.o

.PHONY: all check clean
