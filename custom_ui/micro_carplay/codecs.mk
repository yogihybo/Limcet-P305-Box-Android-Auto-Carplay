# FFmpeg's AAC decoder and Opus, as static libraries. `make setup` fetches the sources.
# CODEC_LIBS is for the box, CODEC_LIBS_PC for the tests (which also make AAC sound, so that has the encoder).

FFMPEG_SRC ?= $(abspath $(CURDIR)/../../build/ffmpeg-8.1.4)
OPUS_SRC   ?= $(abspath $(CURDIR)/../../build/opus-1.6.1)

FFMPEG_OPTIONS := --disable-everything --disable-autodetect --disable-programs --disable-doc --disable-debug \
                  --disable-avformat --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample \
                  --disable-network --disable-pthreads --enable-static --enable-decoder=aac
OPUS_OPTIONS   := --disable-shared --enable-static --disable-doc --disable-extra-programs

CODEC_FLAGS    := -isystem $(FFMPEG_SRC)-arm/include -isystem $(OPUS_SRC)-arm/include
CODEC_LIBS     := $(FFMPEG_SRC)-arm/lib/libavcodec.a $(FFMPEG_SRC)-arm/lib/libavutil.a $(OPUS_SRC)-arm/lib/libopus.a
CODEC_FLAGS_PC := $(CODEC_FLAGS:-arm/include=-pc/include)
CODEC_LIBS_PC  := $(subst -arm/,-pc/,$(CODEC_LIBS))

$(FFMPEG_SRC)-arm/lib/libavcodec.a:
	@test -x $(FFMPEG_SRC)/configure || { echo "FFmpeg not found: run make setup"; exit 1; }
	@mkdir -p $(FFMPEG_SRC)-arm/obj
	cd $(FFMPEG_SRC)-arm/obj && $(FFMPEG_SRC)/configure --prefix=$(FFMPEG_SRC)-arm --enable-cross-compile --target-os=linux \
		--arch=armv7-a --cpu=cortex-a5 --cross-prefix=$(CROSS_COMPILE) $(FFMPEG_OPTIONS)
	$(MAKE) -C $(FFMPEG_SRC)-arm/obj install

$(FFMPEG_SRC)-pc/lib/libavcodec.a:
	@test -x $(FFMPEG_SRC)/configure || { echo "FFmpeg not found: run make setup"; exit 1; }
	@mkdir -p $(FFMPEG_SRC)-pc/obj
	cd $(FFMPEG_SRC)-pc/obj && $(FFMPEG_SRC)/configure --prefix=$(FFMPEG_SRC)-pc --disable-x86asm --cc=$(HOSTCC) \
		$(FFMPEG_OPTIONS) --enable-encoder=aac
	$(MAKE) -C $(FFMPEG_SRC)-pc/obj install

$(FFMPEG_SRC)-%/lib/libavutil.a: $(FFMPEG_SRC)-%/lib/libavcodec.a ;

$(OPUS_SRC)-arm/lib/libopus.a:
	@test -x $(OPUS_SRC)/configure || { echo "Opus not found: run make setup"; exit 1; }
	@mkdir -p $(OPUS_SRC)-arm/obj
	cd $(OPUS_SRC)-arm/obj && $(OPUS_SRC)/configure --prefix=$(OPUS_SRC)-arm --host=$(patsubst %-,%,$(notdir $(CROSS_COMPILE))) \
		CC=$(CROSS_COMPILE)gcc --enable-fixed-point $(OPUS_OPTIONS) CFLAGS="-O2 -ffunction-sections -fdata-sections"
	$(MAKE) -C $(OPUS_SRC)-arm/obj install

$(OPUS_SRC)-pc/lib/libopus.a:
	@test -x $(OPUS_SRC)/configure || { echo "Opus not found: run make setup"; exit 1; }
	@mkdir -p $(OPUS_SRC)-pc/obj
	cd $(OPUS_SRC)-pc/obj && $(OPUS_SRC)/configure --prefix=$(OPUS_SRC)-pc CC=$(HOSTCC) $(OPUS_OPTIONS)
	$(MAKE) -C $(OPUS_SRC)-pc/obj install

.PHONY: codecs
codecs: $(CODEC_LIBS) $(CODEC_LIBS_PC)
