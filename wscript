#
# Pebble wscript build configuration
#
import os.path

top = '.'
out = 'build'


def options(ctx):
    ctx.load('pebble_sdk')


def configure(ctx):
    ctx.load('pebble_sdk')


def build(ctx):
    ctx.load('pebble_sdk')

    build_worker = os.path.exists('worker_src')
    binaries = []

    cached_env = ctx.env
    for platform in ctx.env.TARGET_PLATFORMS:
        ctx.env = ctx.all_envs[platform]
        ctx.set_group(ctx.env.PLATFORM_NAME)
        app_elf = '{}/pebble-app.elf'.format(ctx.env.BUILD_DIR)
        ctx.pbl_build(source=ctx.path.ant_glob('src/c/**/*.c'),
                      target=app_elf, bin_type='app')

        if build_worker:
            worker_elf = '{}/pebble-worker.elf'.format(ctx.env.BUILD_DIR)
            binaries.append({'platform': platform, 'app_elf': app_elf,
                             'worker_elf': worker_elf})
            ctx.pbl_build(source=ctx.path.ant_glob('worker_src/c/**/*.c'),
                          target=worker_elf, bin_type='worker')
        else:
            binaries.append({'platform': platform, 'app_elf': app_elf})
    ctx.env = cached_env

    ctx.set_group('bundle')
    ctx.pbl_bundle(binaries=binaries,
                   js=ctx.path.ant_glob(['src/pkjs/**/*.js',
                                         'src/pkjs/**/*.json']),
                   js_entry_file='src/pkjs/index.js')

    ctx.add_post_fun(strip_sourcemap)


def strip_sourcemap(ctx):
    """Remove pebble-js-app.js.map from the built .pbw.

    Webpack bakes the SDK's absolute include paths into the source map, which
    leaks the build machine's username (…/home/<user>/.local/share/pebble-sdk/…)
    to anyone who unzips the distributed .pbw. The map is only a debugging aid
    and nothing at runtime reads it, so drop it. Also roughly halves the file.
    """
    import glob
    import subprocess
    for pbw in glob.glob('build/*.pbw'):
        listing = subprocess.run(['unzip', '-l', pbw],
                                 capture_output=True, text=True).stdout
        if 'pebble-js-app.js.map' not in listing:
            continue
        subprocess.run(['zip', '-d', pbw, 'pebble-js-app.js.map'],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        print('stripped source map (build-path privacy) from {}'.format(pbw))
