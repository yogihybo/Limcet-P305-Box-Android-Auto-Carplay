# Tests of the open video decoder, on a PC. Nothing here goes on the box.
#
#   make FFMPEG=/path/to/ffmpeg     needs an FFmpeg with x264
FFMPEG ?= ffmpeg
OUT ?= /tmp/video-decoder-test
SEEDS := $(shell seq 1 60)
CFLAGS := -std=gnu11 -Wall -Wextra -g -fsanitize=address,undefined
comma := ,
WRAP := $(foreach f,open close ioctl poll mmap munmap,-Wl$(comma)--wrap=$(f))
ENCODE = $(FFMPEG) -v error -y -f lavfi -i testsrc2=s=800x480:r=30:d=4 -c:v libx264

check:
	mkdir -p $(OUT)
	$(CC) $(CFLAGS) -o $(OUT)/h264_dump h264_dump.c ../h264.c
	$(CC) $(CFLAGS) -isystem ../kernel-headers -o $(OUT)/video-decoder \
		../video_decoder.c ../decode_v4l2.c ../h264.c fake_kernel.c $(WRAP)
	$(ENCODE) -profile:v baseline -g 60 -refs 4 -x264-params slices=3 $(OUT)/base.h264
	$(ENCODE) -profile:v high -bf 0 -refs 5 -x264-params cqm=jvt $(OUT)/high.h264
	for i in $(SEEDS); do python3 make_stream.py $$i $(OUT)/$$i.h264 || exit 1; done
	python3 compare.py $(OUT)/h264_dump $(FFMPEG) $(OUT)/*.h264
	python3 play.py $(OUT)/video-decoder $(OUT)/*.h264

.PHONY: check
