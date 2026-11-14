#include "lvgl/lvgl.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>

#define SCR_W 128
#define SCR_H 64

static uint8_t *fbp;          /* framebuffer đã mmap */
static int      fb_stride;    /* số byte mỗi dòng (=16) */

static lv_obj_t *bar;
static lv_obj_t *lbl_pct;

/* ---------- Display driver ---------- */
static void fb_flush(lv_disp_drv_t *drv, const lv_area_t *a, lv_color_t *c)
{
    for (int y = a->y1; y <= a->y2; y++) {
        for (int x = a->x1; x <= a->x2; x++) {
            uint8_t *p   = &fbp[y * fb_stride + (x >> 3)];
            uint8_t mask = 1 << (x & 7);          /* LSB-first */
            if (c->full) *p |=  mask;             /* pixel sáng */
            else         *p &= ~mask;             /* pixel tối  */
            c++;
        }
    }
    lv_disp_flush_ready(drv);
}

static int fb_init(void)
{
    int fd = open("/dev/fb0", O_RDWR);
    if (fd < 0) { perror("open /dev/fb0"); return -1; }

    struct fb_var_screeninfo vi;
    struct fb_fix_screeninfo fi;
    ioctl(fd, FBIOGET_VSCREENINFO, &vi);
    ioctl(fd, FBIOGET_FSCREENINFO, &fi);
    printf("fb: %ux%u, %u bpp, stride=%u\n",
           vi.xres, vi.yres, vi.bits_per_pixel, fi.line_length);

    fb_stride = fi.line_length;
    fbp = mmap(NULL, fi.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (fbp == MAP_FAILED) { perror("mmap"); return -1; }
    return 0;
}

/* ---------- Animation ---------- */
static void anim_cb(void *obj, int32_t v)
{
    lv_bar_set_value((lv_obj_t *)obj, v, LV_ANIM_OFF);
    lv_label_set_text_fmt(lbl_pct, "%d%%", (int)v);
}

/* ---------- UI ---------- */
static void ui_create(void)
{
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);   /* nền đen, chữ trắng */
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

    /* Chữ phía trên */
    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "Loading...");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -18);

    /* Progress bar ở giữa */
    bar = lv_bar_create(scr);
    lv_obj_set_size(bar, 100, 12);
    lv_obj_align(bar, LV_ALIGN_CENTER, 0, 0);
    lv_bar_set_range(bar, 0, 100);

    /* viền trắng + phần fill trắng */
    lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_color(bar, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_border_width(bar, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, 2, LV_PART_INDICATOR);

    /* Phần trăm phía dưới */
    lbl_pct = lv_label_create(scr);
    lv_label_set_text(lbl_pct, "0%");
    lv_obj_set_style_text_color(lbl_pct, lv_color_white(), 0);
    lv_obj_align(lbl_pct, LV_ALIGN_CENTER, 0, 18);

    /* Animation chạy 0 -> 100, lặp vô hạn */
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, bar);
    lv_anim_set_exec_cb(&a, anim_cb);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_time(&a, 4000);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
}

int main(void)
{
    if (fb_init() < 0) return 1;

    lv_init();

    static lv_disp_draw_buf_t draw_buf;
    static lv_color_t buf[SCR_W * SCR_H];
    lv_disp_draw_buf_init(&draw_buf, buf, NULL, SCR_W * SCR_H);

    static lv_disp_drv_t drv;
    lv_disp_drv_init(&drv);
    drv.draw_buf = &draw_buf;
    drv.flush_cb = fb_flush;
    drv.hor_res  = SCR_W;
    drv.ver_res  = SCR_H;
    lv_disp_t *disp = lv_disp_drv_register(&drv);

    lv_theme_t *th = lv_theme_mono_init(disp, true, &lv_font_montserrat_12);
    lv_disp_set_theme(disp, th);

    ui_create();

    while (1) {
        lv_timer_handler();
        usleep(5000);
        lv_tick_inc(5);
    }
    return 0;
}