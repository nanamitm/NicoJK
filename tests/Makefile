CXXFLAGS := -std=c++11 -Wall -Wextra -pedantic-errors -O2 $(CXXFLAGS)

all: importlog_test
importlog_test: importlog_test.cpp ../ImportLogUtil.cpp $(wildcard ../*.h)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(LDFLAGS) $(TARGET_ARCH) -o $@ $(filter-out %.h, $^)
check: importlog_test
	./importlog_test
clean:
	$(RM) importlog_test

.PHONY: all check clean
