/* Register names/offsets from MiyooCFW suniv lcdc.h and debe.h (GPL-2.0-or-later). */
/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option)any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA 02111-1307 USA
 */

#ifndef FLIP_V90_REGISTERS_H
#define FLIP_V90_REGISTERS_H

#define DEBE_MODE_CTRL_REG           0x800
#define DEBE_DISP_SIZE_REG           0x808
#define DEBE_LAY0_SIZE_REG           0x810
#define DEBE_LAY0_LINEWIDTH_REG      0x840
#define DEBE_LAY0_FB_ADDR_REG        0x850
#define DEBE_LAY0_FB_HI_ADDR_REG     0x860
#define DEBE_REGBUFF_CTRL_REG        0x870
#define DEBE_LAY0_ATT_CTRL_REG1      0x8A0
#define TCON_CTRL_REG                0x000
#define TCON_INT_REG0                0x004
#define TCON0_CTRL_REG               0x040
#define TCON_CLK_CTRL_REG            0x044
#define TCON0_BASIC_TIMING_REG0      0x048
#define TCON0_BASIC_TIMING_REG1      0x04C
#define TCON0_BASIC_TIMING_REG2      0x050
#define TCON0_BASIC_TIMING_REG3      0x054
#define TCON0_HV_TIMING_REG          0x058
#define TCON0_CPU_IF_REG             0x060
#define TCON0_CPU_WR_REG             0x064
#define TCON0_IO_CTRL_REG0           0x088
#define TCON0_IO_CTRL_REG1           0x08C
#define TCON1_IO_CTRL_REG1           0x0F4

#endif
