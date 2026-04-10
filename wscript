
import rtems_waf.rtems as rtems

def options(opt):
    rtems.options(opt)

def init(ctx):
    rtems.init(ctx)

def configure(conf):
    rtems.configure(conf)

def build(bld):
    rtems.build(bld)
    

    lvgl_src = bld.path.ant_glob('lvgl/src/**/*.c')
    
    bld(features = 'c cprogram',
        target   = 'dashboard.exe',
        source   = ['main.c'] + lvgl_src,
        includes = ['.', 'lvgl'],
        lib      = ['m'])
