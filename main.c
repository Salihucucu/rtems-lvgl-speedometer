#include <rtems.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl/lvgl.h"

/* Screen Resolution and Color Depth (RGB565 - 16 Bit) */
#define MY_DISP_HOR_RES 640
#define MY_DISP_VER_RES 480

/* Fixed Physical VRAM Address (Allowed by MMU) */
#define LCD_FB_ADDR 0x41000000 

/* PL111 LCD Controller Register Addresses (RealView PBX-A9) */
#define PL111_BASE   0x10020000
#define PL111_TIM0   (*(volatile uint32_t*)(PL111_BASE + 0x00))
#define PL111_TIM1   (*(volatile uint32_t*)(PL111_BASE + 0x04))
#define PL111_TIM2   (*(volatile uint32_t*)(PL111_BASE + 0x08))
#define PL111_TIM3   (*(volatile uint32_t*)(PL111_BASE + 0x0C))
#define PL111_UPBASE (*(volatile uint32_t*)(PL111_BASE + 0x10))
#define PL111_CNTRL  (*(volatile uint32_t*)(PL111_BASE + 0x18))

/* PL111 Control Register Flags */
#define PL111_CTRL_EN     (1 << 0)   
#define PL111_CTRL_BPP16  (4 << 1)   
#define PL111_CTRL_TFT    (1 << 5)   
#define PL111_CTRL_BGR    (1 << 8)   
#define PL111_CTRL_PWR    (1 << 11)  

/* PL111 Hardware Initialization Function */
static void pl111_hardware_init(void) {
    PL111_TIM0 = 0x3f1f3f9c;
    PL111_TIM1 = 0x090b61df;
    PL111_TIM2 = 0x067f1800;
    PL111_TIM3 = 0x00000000;

    /* Set VRAM address for hardware */
    PL111_UPBASE = LCD_FB_ADDR;

    /* Enable display */
    PL111_CNTRL = (PL111_CTRL_EN | PL111_CTRL_BPP16 | PL111_CTRL_TFT | PL111_CTRL_BGR | PL111_CTRL_PWR);
}

/* LVGL Display Flush Callback */
void my_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map) {
    int32_t x, y;
    int32_t w = area->x2 - area->x1 + 1;
    uint16_t * buf16 = (uint16_t *)px_map;
    
    /* Pointer to direct physical VRAM address */
    uint16_t * fb = (uint16_t *)LCD_FB_ADDR;

    /* Write pixels to physical memory */
    for(y = area->y1; y <= area->y2; y++) {
        for(x = area->x1; x <= area->x2; x++) {
            fb[y * MY_DISP_HOR_RES + x] = buf16[(y - area->y1) * w + (x - area->x1)];
        }
    }
    
    lv_display_flush_ready(disp);
}

/* RTEMS Main Task */
rtems_task Init(rtems_task_argument argument) {
    printf("[SYSTEM] Initializing LVGL Engine. VRAM Address: 0x%X\n", LCD_FB_ADDR);
    fflush(stdout);

    /* 1. Initialize Hardware LCD Driver */
    pl111_hardware_init();

    /* 2. Clear VRAM residuals with black background */
    memset((void*)LCD_FB_ADDR, 0x00, MY_DISP_HOR_RES * MY_DISP_VER_RES * 2);

    /* 3. Initialize LVGL Core */
    lv_init();

    /* 4. Create Display and Bind Flush Callback */
    lv_display_t * disp = lv_display_create(MY_DISP_HOR_RES, MY_DISP_VER_RES);
    lv_display_set_flush_cb(disp, my_flush_cb);

    /* 5. LVGL Draw Buffer */
    static uint16_t draw_buf[MY_DISP_HOR_RES * 40];
    lv_display_set_buffers(disp, draw_buf, NULL, sizeof(draw_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);

    /* 6. Create UI Elements */
    lv_obj_t * scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), LV_PART_MAIN);

    /* Create Arc Object */
    lv_obj_t * arc = lv_arc_create(scr);
    lv_obj_set_size(arc, 250, 250); /* Radius setting */
    lv_arc_set_rotation(arc, 135); /* Shifts the start angle to bottom-left */
    lv_arc_set_bg_angles(arc, 0, 270); /* Total arc length (270 degrees) */
    lv_arc_set_range(arc, 0, 260); /* Speed limits (0 - 260 km/h) */
    lv_obj_align(arc, LV_ALIGN_CENTER, 0, 0);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE); /* Disable user interaction */

    /* Arc Styles (Color and Thickness) */
    lv_obj_set_style_arc_color(arc, lv_color_hex(0x333333), LV_PART_MAIN); /* Background arc (Dark Gray) */
    lv_obj_set_style_arc_width(arc, 15, LV_PART_MAIN);
    
    lv_obj_set_style_arc_color(arc, lv_color_hex(0x00AAFF), LV_PART_INDICATOR); /* Filled part (Turquoise/Blue) */
    lv_obj_set_style_arc_width(arc, 15, LV_PART_INDICATOR);
    
    lv_obj_set_style_bg_opa(arc, 0, LV_PART_KNOB); /* Hides the knob at the end */

    /* Create Speed Label (Aligned to the center of the arc) */
    lv_obj_t * speed_label = lv_label_create(scr);
    lv_obj_set_style_text_color(speed_label, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_align(speed_label, LV_ALIGN_CENTER, 0, 0);
    
    int speed = 0;

    /* Force LVGL to render the entire screen on first pass */
    lv_obj_invalidate(scr);

    /* 7. Main Operating Loop */
    while(1) {
        speed = (speed + 2) % 261;
        
        /* Update text */
        char buf_s[16];
        sprintf(buf_s, "%d km/h", speed);
        lv_label_set_text(speed_label, buf_s);

        /* Update arc value */
        lv_arc_set_value(arc, speed);

        lv_tick_inc(10);
        lv_timer_handler();
        
        rtems_task_wake_after(rtems_clock_get_ticks_per_second() / 100);
    }
}

#define CONFIGURE_APPLICATION_NEEDS_CLOCK_DRIVER
#define CONFIGURE_APPLICATION_NEEDS_CONSOLE_DRIVER
#define CONFIGURE_MAXIMUM_TASKS 5
#define CONFIGURE_RTEMS_INIT_TASKS_TABLE
#define CONFIGURE_INIT
#include <rtems/confdefs.h>
