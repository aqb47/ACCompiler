CC = gcc
TARGET := ac
SOURCES := $(wildcard src/*.c)
HEADERS := $(wildcard include/*.h)

CPPFLAGS += -Iinclude
CFLAGS ?= -O2 -g
PROJECT_CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Wformat=2 \
	-Werror=format-security -fstack-protector-strong -fPIE \
	-D_FORTIFY_SOURCE=2
LDFLAGS += -pie -Wl,-z,relro,-z,now

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PROJECT_CFLAGS) $(SOURCES) $(LDFLAGS) -o $@

clean:
	rm -f $(TARGET)
