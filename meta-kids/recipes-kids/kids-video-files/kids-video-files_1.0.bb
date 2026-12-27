SUMMARY = "The videos of KIDS_VIDEOS"
DESCRIPTION = "Downloads the videos that KIDS_VIDEOS in local.conf names. For private use: \
an image with them must not be passed on."
HOMEPAGE = "https://github.com/thomas-roos/yocto-kids-linux"
SECTION = "multimedia"
LICENSE = "LicenseRef-kids-video-files"
LIC_FILES_CHKSUM = "file://LICENSE.videos;md5=f42759583fe2a73723b743394ee33b2d"
NO_GENERIC_LICENSE[kids-video-files] = "LICENSE.videos"

DEPENDS = "ca-certificates-native ffmpeg-native python3-yt-dlp-native"

SRC_URI = "file://LICENSE.videos"

S = "${UNPACKDIR}"

# KIDS_VIDEOS: links, or full paths of text files with one link per line
# Small enough for old laptops. VP9 and Opus are free of patent fees.
KIDS_VIDEO_FORMAT ?= "bv*[vcodec^=vp][height<=480][fps<=30]+ba[acodec=opus]"
KIDS_VIDEO_DIR = "${DL_DIR}/kids-videos"

inherit python3native

def kids_video_links(d):
    links = []
    for word in (d.getVar("KIDS_VIDEOS") or "").split():
        if not word.startswith("/"):
            links.append(word)
            continue
        bb.parse.mark_dependency(d, word)
        try:
            with open(word) as f:
                links += [l.strip() for l in f if not l.lstrip().startswith("#")]
        except OSError as e:
            raise bb.parse.SkipRecipe(f"KIDS_VIDEOS: {e}")
    return " ".join(dict.fromkeys(filter(None, links)))
VIDEO_LINKS := "${@kids_video_links(d)}"

python () {
    if not d.getVar("VIDEO_LINKS"):
        raise bb.parse.SkipRecipe("KIDS_VIDEOS in local.conf names no videos")
}

def kids_video_file(link):
    import hashlib
    return hashlib.sha256(link.encode()).hexdigest()[:16]

# Each video is downloaded once and stays in DL_DIR
python do_download() {
    import os
    import subprocess
    import time

    folder = d.getVar("KIDS_VIDEO_DIR")
    bb.utils.mkdirhier(folder)
    env = dict(os.environ, PATH=d.getVar("PATH"), HOME=d.getVar("WORKDIR"),
               SSL_CERT_FILE=d.expand("${STAGING_ETCDIR_NATIVE}/ssl/certs/ca-certificates.crt"))
    for name in ("http_proxy", "https_proxy", "no_proxy"):
        if d.getVar(name):
            env[name] = d.getVar(name)
    failed = []
    for link in d.getVar("VIDEO_LINKS").split():
        name = os.path.join(folder, kids_video_file(link))
        if os.path.exists(name + ".webm") and os.path.exists(name + ".png"):
            continue
        bb.plain(f"Downloading {link}")
        # YouTube refuses now and then (HTTP 403), and it works a moment later
        for pause in (0, 10, 30):
            time.sleep(pause)
            done = subprocess.run(
                ["yt-dlp", "--ignore-config", "--no-playlist", "--no-progress", "--no-cache-dir",
                 "--format", d.getVar("KIDS_VIDEO_FORMAT"), "--merge-output-format", "webm",
                 "--write-thumbnail", "--convert-thumbnails", "png",
                 "--postprocessor-args", "ThumbnailsConvertor+ffmpeg_o:-vf scale=480:270",
                 "--output", name + ".%(ext)s", "--", link],
                env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            bb.note(done.stdout)
            if not done.returncode:
                break
        if done.returncode or not os.path.exists(name + ".webm"):
            failed.append(f"{link}\n{done.stdout[-1000:]}")
    if failed:
        bb.fatal("Not downloaded. Is the link right, and yt-dlp up to date?\n" + "\n".join(failed))
}
addtask download after do_prepare_recipe_sysroot before do_install
do_download[network] = True
do_download[vardeps] += "VIDEO_LINKS KIDS_VIDEO_FORMAT"

# The number in front keeps the order of the list
python do_install() {
    import os
    import shutil

    folder = d.expand("${D}${datadir}/kids-videos/videos")
    bb.utils.mkdirhier(folder)
    for nr, link in enumerate(d.getVar("VIDEO_LINKS").split(), 1):
        name = kids_video_file(link)
        for end in (".webm", ".png"):
            file = os.path.join(folder, f"{nr:03d}-{name}{end}")
            shutil.copyfile(os.path.join(d.getVar("KIDS_VIDEO_DIR"), name + end), file)
            os.chmod(file, 0o644)
}

# Private: nothing of it goes into the shared cache
SSTATE_SKIP_CREATION = True

FILES:${PN} += "${datadir}/kids-videos"
