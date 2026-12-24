# The archiver class, with a fix for Rust crates with a "+" in their version, such as
# toml 1.1.8+spec-1.1.0: do_ar_original passes every URL through encodeurl(), which makes
# "%2B" of it, and then the file is not found.
# The crate fetcher of BitBake has to unquote it, a patch for bitbake-devel is ready.
# Remove this class once it is fixed there.
inherit archiver

python do_ar_original:prepend () {
    import shutil

    crates = [u for u in d.getVar('SRC_URI').split() if u.startswith('crate://')]
    if crates:
        fetch = bb.fetch.Fetch(crates, d)
        for url in crates:
            shutil.copy(fetch.localpath(url), d.getVar('ARCHIVER_OUTDIR'))
        others = [u for u in d.getVar('SRC_URI').split() if u not in crates]
        d.setVar('SRC_URI', ' '.join(others))
}
