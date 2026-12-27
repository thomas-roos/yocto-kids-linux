# kids-video-files puts picture and sound of a video into one file with it, on the build
# PC. Nothing of it gets into the image. To be sent to openembedded-core.
PACKAGECONFIG:class-native = "avcodec avformat avfilter swscale swresample avdevice libopus vpx zlib"
BBCLASSEXTEND = "native"
