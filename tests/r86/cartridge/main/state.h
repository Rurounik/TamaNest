// SPDX-License-Identifier: GPL-3.0-or-later
// Test-only field transfer between little-endian hosts and S3. Never transfer
// pointers, JIT tables or host padding. tc_init owns the address mappings.
#define PLUS_STATE(IO) \
 IO(r) IO(sp) IO(alr) IO(ahr) IO(ttbr) IO(idir) IO(dbbr) IO(pc) IO(nzcv) \
 IO(flash_busy) IO(flash_autoselect) IO(f_n) IO(f_z) IO(f_v) IO(f_c) IO(f_ie) \
 IO(il) IO(psr_rest) IO(ext_count) IO(ext_val) IO(halted) IO(halt_hard) \
 IO(wake_at) IO(cycles) IO(evt) IO(ovl.base) IO(ovl.n) IO(a0ram) IO(ivram) \
 IO(dstram) IO(ioram) IO(cmu) IO(lcd.cmd) IO(lcd.argc) IO(lcd.args) \
 IO(lcd.xs) IO(lcd.xe) IO(lcd.ys) IO(lcd.ye) IO(lcd.cx) IO(lcd.cy) \
 IO(lcd.madctl) IO(lcd.colmod) IO(lcd.sleep_out) IO(lcd.disp_on) IO(lcd.inverted) \
 IO(lcd.pix_buf) IO(lcd.pix_n) IO(lcd.dx0) IO(lcd.dy0) IO(lcd.dx1) IO(lcd.dy1) \
 IO(t16) IO(pending_irq) IO(pending_level) IO(wake_req) IO(last_tick) IO(btn_mask) \
 IO(rtc_cyc) IO(rtc_irq_cyc) IO(flash_state) IO(flash_dirty) IO(flash_op_data) \
 IO(flash_toggle) IO(lcd_writes) IO(ovl_blk) IO(flash_big_ops) IO(pg_blk) IO(pg_map)
