# define the module name - make sure name is max 8 characters
MODULE_NAME = mlv_play
MODULE_OBJS = $(BUILD_DIR)/mlv_play.o $(BUILD_DIR)/video.bmp.rsc
TOP_DIR = ../../..

# include modules environment
include $(TOP_DIR)/modules/Makefile
.DEFAULT_GOAL := $(BUILD_DIR)/module_complete

# 70D MLV playback experiment: this module is the CPU-render hot path on the
# 70D (the EOS M image engine is not used there).  Optimize this module more
# aggressively than the size-oriented -Os used by the rest of ML; the last
# -O flag wins.  Verify on camera before shipping.
CFLAGS += -O3 -funroll-loops -Wno-error=stringop-truncation

$(BUILD_DIR)/video.bmp.rsc: video.bmp
	$(LD) -r -b binary -o $@ $<
