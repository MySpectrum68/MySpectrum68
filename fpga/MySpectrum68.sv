module emu
(
input         CLK_50M,
input         RESET,
inout  [45:0] HPS_BUS,

output        CLK_VIDEO,
output        CE_PIXEL,
output  [7:0] VIDEO_ARX,
output  [7:0] VIDEO_ARY,

output  [7:0] VGA_R,
output  [7:0] VGA_G,
output  [7:0] VGA_B,
output        VGA_HS,
output        VGA_VS,
output        VGA_DE,
output        VGA_F1,
output [1:0]  VGA_SL,
output        VGA_SCALER,
output        VGA_DISABLE,

input  [11:0] HDMI_WIDTH,
input  [11:0] HDMI_HEIGHT,
output        HDMI_FREEZE,
	output        HDMI_BLACKOUT,
	output        HDMI_BOB_DEINT,
	input         LFB_EN,
	input  [3:0]  LFB_FMT,
	input  [31:0] LFB_BASE,
	input  [11:0] LFB_WIDTH,
	input  [11:0] LFB_HEIGHT,
	input  [11:0] LFB_STRIDE,
	input         OSD_STATUS,

output        LED_USER,
output  [1:0] LED_POWER,
output  [1:0] LED_DISK,

output [1:0]  BUTTONS,

input         CLK_AUDIO,
output [15:0] AUDIO_L,
output [15:0] AUDIO_R,
output        AUDIO_S,
output  [1:0] AUDIO_MIX,

inout   [3:0] ADC_BUS,

output        SD_SCK,
output        SD_MOSI,
input         SD_MISO,
output        SD_CS,
input         SD_CD,

output [12:0] SDRAM_A,
inout  [15:0] SDRAM_DQ,
output        SDRAM_DQML,
output        SDRAM_DQMH,
output        SDRAM_nWE,
output        SDRAM_nCAS,
output        SDRAM_nRAS,
output        SDRAM_nCS,
output  [1:0] SDRAM_BA,
output        SDRAM_CLK,
output        SDRAM_CKE,

output        DDRAM_CLK,
input         DDRAM_BUSY,
output  [7:0] DDRAM_BURSTCNT,
output [28:0] DDRAM_ADDR,
input  [63:0] DDRAM_DOUT,
input         DDRAM_DOUT_READY,
output        DDRAM_RD,
output [63:0] DDRAM_DIN,
output  [7:0] DDRAM_BE,
output        DDRAM_WE,

input         UART_CTS,
output        UART_RTS,
input         UART_RXD,
output        UART_TXD,
output        UART_DTR,
input         UART_DSR,

input   [6:0] USER_IN,
output  [6:0] USER_OUT
);

assign ADC_BUS  = 'Z;
assign USER_OUT = '1;
assign {UART_RTS, UART_TXD, UART_DTR} = 0;
assign {SD_SCK, SD_MOSI, SD_CS} = 'Z;
assign {SDRAM_DQ, SDRAM_A, SDRAM_BA, SDRAM_CLK, SDRAM_CKE, SDRAM_DQML, SDRAM_DQMH, SDRAM_nWE, SDRAM_nCAS, SDRAM_nRAS, SDRAM_nCS} = 'Z;
assign VGA_SL = 0;
assign VGA_F1 = 0;
assign VGA_SCALER = 0;
assign VGA_DISABLE = 0;
assign {HDMI_FREEZE, HDMI_BLACKOUT, HDMI_BOB_DEINT} = 0;

assign AUDIO_S = 0;
assign AUDIO_L = beep_out ? 16'h1800 : 16'h0000;
assign AUDIO_R = beep_out ? 16'h1800 : 16'h0000;
assign AUDIO_MIX = 0;

assign LED_USER  = ~cpu_nReset;
assign LED_DISK  = 0;
assign LED_POWER = 0;
assign BUTTONS   = 0;

assign VIDEO_ARX = 8'd4;
assign VIDEO_ARY = 8'd3;

`include "build_id.v"
localparam CONF_STR = {
"myspectrum68;;",
"F1,ROM,Load boot.rom;",
"F2,ELFBASBIN,Load Program;",
"S0,SAV,Mount Log;",
	"S1,IMGVHD,Mount Disk A;",
"O1,CPU Mode,68000,68020;",
"O6,DMA Accelerator,On,Off;",
"J1,A,B,C,X,Y,Z,L,R,Start,Select,Home;",
"jn,A,B,C,X,Y,Z,L,R,Start,Select,Home;",
"R2,Reset;",
"R3,Save Boot Log to SD;",
"R4,NMI (Return to Menu);",
"O5,Debug Hex Log,Off,On;",
"V,v",`BUILD_DATE
};

wire [31:0] status;
wire  [1:0] buttons;
wire        forced_scandoubler;
wire [15:0] joystick_0;
wire [15:0] joystick_1;
wire [10:0] ps2_key;
wire [24:0] ps2_mouse;
wire        ioctl_download;
wire        ioctl_wait;
wire [15:0] ioctl_index;
wire        ioctl_wr;
wire [26:0] ioctl_addr;
wire  [7:0] ioctl_dout;
wire        bootrom_loaded;
wire        bootrom_wait;
wire        bootrom_req;
wire        rom_from_sd;
wire [22:0] bootrom_addr;
wire [15:0] bootrom_din;

reg  [31:0] sd_lba;
reg         sd_wr;
wire [1:0] sd_ack;
wire  [8:0] sd_buff_addr;
wire  [7:0] sd_buff_dout;
wire  [7:0] sd_buff_din;
wire        sd_buff_wr;
wire [1:0] img_mounted;
wire        img_readonly;
wire [63:0] img_size;
reg         status2_d;
reg         sd_ack_d;

always @(posedge clk_sys) begin
	status2_d <= status[3];
	sd_ack_d  <= sd_ack[0];
	if (!cpu_nReset) begin
		sd_lba <= 32'd0;
		sd_wr  <= 1'b0;
	end else begin
		if (status[3] && !status2_d && !sd_wr) begin
			sd_lba <= 32'd0;
			sd_wr  <= 1'b1;
		end else if (sd_wr && !sd_ack[0] && sd_ack_d) begin
			if (sd_lba == 32'd7) begin
				sd_wr  <= 1'b0;
				sd_lba <= 32'd0;
			end else begin
				sd_lba <= sd_lba + 32'd1;
			end
		end
	end
end

// --- [FINAL SD BRIDGE] S1 (IMGVHD): 8-bit hps_io <-> 16-bit Big-Endian SD_BUF (0xF00C00..0xF00DFF) ---
(* ramstyle = "M10K" *) reg [15:0] sd_sec_buf [0:255];
reg [31:0] sd_disk_lba;
reg        sd_disk_rd_req;
reg        sd_disk_wr_req;
reg        sd_disk_mounted;
reg [19:0] sd_disk_wdog;
reg        sd_ack1_d1;

always @(posedge clk_sys) begin
    if (!pll_locked) begin
        sd_disk_mounted <= 1'b0;
    end else if (img_mounted[1]) begin
        sd_disk_mounted <= (img_size != 64'd0);
    end
end

wire sd_cpu_buf_sel = sel_io && (cpu_addr[15:9] == 7'b0000110); // 0xF00C00..0xF00DFF (512 bytes)
reg [15:0] sd_cpu_buf_q;

reg        sd_cpu_wr_pend;
reg [7:0]  sd_cpu_pend_addr;
reg [15:0] sd_cpu_pend_data;
reg [1:0]  sd_cpu_pend_be;

always @(posedge clk_sys) begin
    if (!cpu_nReset) begin
        sd_cpu_wr_pend <= 1'b0;
    end else if (sd_buff_wr && sd_ack[1]) begin
        if (!sd_buff_addr[0])
            sd_sec_buf[sd_buff_addr[8:1]][15:8] <= sd_buff_dout[7:0];
        else
            sd_sec_buf[sd_buff_addr[8:1]][7:0]  <= sd_buff_dout[7:0];
        if (cpu_clkena && sd_cpu_buf_sel && cpu_write) begin
            sd_cpu_wr_pend   <= 1'b1;
            sd_cpu_pend_addr <= cpu_addr[8:1];
            sd_cpu_pend_data <= cpu_dout;
            sd_cpu_pend_be   <= {!cpu_nUDS, !cpu_nLDS};
        end
    end else if (sd_cpu_wr_pend) begin
        if (sd_cpu_pend_be[1]) sd_sec_buf[sd_cpu_pend_addr][15:8] <= sd_cpu_pend_data[15:8];
        if (sd_cpu_pend_be[0]) sd_sec_buf[sd_cpu_pend_addr][7:0]  <= sd_cpu_pend_data[7:0];
        sd_cpu_wr_pend <= 1'b0;
    end else if (cpu_clkena && sd_cpu_buf_sel && cpu_write) begin
        if (!cpu_nUDS) sd_sec_buf[cpu_addr[8:1]][15:8] <= cpu_dout[15:8];
        if (!cpu_nLDS) sd_sec_buf[cpu_addr[8:1]][7:0]  <= cpu_dout[7:0];
    end
    sd_cpu_buf_q <= sd_sec_buf[cpu_addr[8:1]];
end

wire [7:0] sd_hps_din = !sd_buff_addr[0] ? sd_sec_buf[sd_buff_addr[8:1]][15:8] : sd_sec_buf[sd_buff_addr[8:1]][7:0];

always @(posedge clk_sys) begin
    if (sys_reset) begin
        sd_disk_lba    <= 32'd0;
        sd_disk_rd_req <= 1'b0;
        sd_disk_wr_req <= 1'b0;
        sd_disk_wdog   <= 20'd0;
    end else begin
        if (cpu_clkena && sel_io && cpu_write) begin
            case (cpu_addr[15:1])
                15'h04A8: sd_disk_lba[31:16] <= cpu_dout; // 0xF00950 SD_LBA_HI
                15'h04A9: sd_disk_lba[15:0]  <= cpu_dout; // 0xF00952 SD_LBA_LO
                15'h04AA: begin                           // 0xF00954 SD_CTRL
                    if (cpu_dout[0] && sd_disk_mounted) begin
                        sd_disk_rd_req <= 1'b1;
                        sd_disk_wdog   <= 20'd0;
                    end else if (cpu_dout[1] && sd_disk_mounted) begin
                        sd_disk_wr_req <= 1'b1;
                        sd_disk_wdog   <= 20'd0;
                    end
                end
            endcase
        end
        sd_ack1_d1 <= sd_ack[1];
        if (sd_disk_rd_req || sd_disk_wr_req) begin
            sd_disk_wdog <= sd_disk_wdog + 20'd1;
            if ((!sd_ack[1] && sd_ack1_d1) || sd_disk_wdog == 20'hFFFFF) begin
                sd_disk_rd_req <= 1'b0;
                sd_disk_wr_req <= 1'b0;
            end
        end
    end
end


// --- [EXT_BUS DIRECT SD BRIDGE] Прямой доступ Linux ARM к папке /media/fat/games/MySpectrum68 ---
wire [35:0] EXT_BUS;
(* ramstyle = "M10K" *) reg [15:0] ext_xfer_buf [0:255]; // 0xF00E00..0xF00FFF (512 B)
reg [15:0] ext_cmd_reg;
reg [31:0] ext_len_reg;
reg [15:0] ext_dev_reg;
reg [31:0] ext_name_ptr;
reg [31:0] ext_ptr_reg;
reg [31:0] osd_f2_len_reg;
reg        osd_f2_has_len;
reg        osd_f2_clear_d;
reg        ext_busy;
reg [24:0] ext_wdog;

wire ext_buf_cpu_sel = sel_io && (cpu_addr[15:9] == 7'b0000111);
reg [15:0] ext_buf_cpu_q;

wire        ext_cs   = EXT_BUS[34];
wire        ext_we   = EXT_BUS[33];
wire        ext_rd   = EXT_BUS[32];
wire [15:0] ext_addr = EXT_BUS[31:16];
wire [15:0] ext_din  = EXT_BUS[15:0];
reg  [15:0] ext_dout;
assign EXT_BUS[15:0] = (ext_cs && ext_rd && !ext_we) ? ext_dout : 16'hZZZZ;

always @(posedge clk_sys) begin
    if (cpu_clkena && ext_buf_cpu_sel && cpu_write) begin
        if (!cpu_nUDS) ext_xfer_buf[cpu_addr[8:1]][15:8] <= cpu_dout[15:8];
        if (!cpu_nLDS) ext_xfer_buf[cpu_addr[8:1]][7:0]  <= cpu_dout[7:0];
    end else if (ext_cs && ext_we && ext_addr[15:9] == 7'b0000111) begin
        ext_xfer_buf[ext_addr[8:1]] <= ext_din;
    end
    ext_buf_cpu_q <= ext_xfer_buf[cpu_addr[8:1]];
end

always @(posedge clk_sys) begin
    if (sys_reset) begin
        ext_cmd_reg <= 16'h00FF;
        ext_len_reg <= 32'd0;
        ext_name_ptr <= 32'd0;
        ext_dev_reg <= 16'd0;
        ext_ptr_reg <= 32'd0;
        ext_busy    <= 1'b0;
        ext_wdog    <= 25'd0;
    end else begin
        if (cpu_clkena && sel_io && cpu_write) begin
            case (cpu_addr[15:1])
                15'h0488: ext_name_ptr[31:16] <= cpu_dout;
                15'h0489: ext_name_ptr[15:0]  <= cpu_dout;
                15'h048F: ext_dev_reg         <= cpu_dout;
                15'h048A: ext_ptr_reg[31:16] <= cpu_dout;
                15'h048B: ext_ptr_reg[15:0]  <= cpu_dout;
                15'h048C: ext_len_reg[31:16] <= cpu_dout;
                15'h048D: ext_len_reg[15:0]  <= cpu_dout;
                15'h048E: begin
                    if (!cpu_nUDS) ext_cmd_reg[15:8] <= cpu_dout[15:8];
                    if (!cpu_nLDS) ext_cmd_reg[7:0]  <= cpu_dout[7:0];
                    if ((!cpu_nUDS && !cpu_nLDS) && cpu_dout != 16'h0000 && cpu_dout != 16'h00FF) begin
                        ext_busy <= 1'b1;
                        ext_wdog <= 25'd0;
                    end
                end
            endcase
        end
        if (ext_cs && ext_we) begin
            case (ext_addr[15:1])
                15'h048C: ext_len_reg[31:16] <= ext_din;
                15'h048D: ext_len_reg[15:0]  <= ext_din;
                15'h048E: begin
                    ext_cmd_reg <= ext_din;
                    if (ext_din == 16'h00FF) ext_busy <= 1'b0;
                end
            endcase
        end
        if (ext_busy) begin
            ext_wdog <= ext_wdog + 25'd1;
            if (ext_wdog == 25'h1FFFFFF) begin
                ext_busy    <= 1'b0;
                ext_len_reg <= 32'hFFFFFFFF;
                ext_cmd_reg <= 16'h00FF;
            end
        end
    end
end

always @(*) begin
    if (ext_addr[15:9] == 7'b0000111) ext_dout = ext_xfer_buf[ext_addr[8:1]];
    else case (ext_addr[15:1])
        15'h0488: ext_dout = ext_name_ptr[31:16];
        15'h0489: ext_dout = ext_name_ptr[15:0];
        15'h048F: ext_dout = ext_dev_reg;
        15'h048A: ext_dout = ext_ptr_reg[31:16];
        15'h048B: ext_dout = ext_ptr_reg[15:0];
        15'h048C: ext_dout = ext_len_reg[31:16];
        15'h048D: ext_dout = ext_len_reg[15:0];
        15'h048E: ext_dout = ext_busy ? 16'h0001 : ext_cmd_reg;
        default:  ext_dout = 16'h0000;
    endcase
end
// ext_bus_bridge marker

hps_io #(.CONF_STR(CONF_STR), .VDNUM(2)) hps_io
(
.clk_sys(clk_sys),
.HPS_BUS(HPS_BUS[45:0]),
.EXT_BUS(EXT_BUS),
.gamma_bus(),
.forced_scandoubler(forced_scandoubler),
.buttons(buttons),
.status(status),
.sd_lba('{sd_disk_lba, sd_lba}),
.sd_blk_cnt('{6'd0, 6'd0}),
.sd_rd({sd_disk_rd_req, 1'b0}),
.sd_wr({sd_disk_wr_req, sd_wr}),
.sd_ack(sd_ack),
.sd_buff_addr(sd_buff_addr),
.sd_buff_dout(sd_buff_dout),
.sd_buff_din('{sd_hps_din, sd_buff_din}),
.sd_buff_wr(sd_buff_wr),
.img_mounted(img_mounted),
.img_readonly(img_readonly),
.img_size(img_size),
.joystick_0(joystick_0),
.joystick_1(joystick_1),
.ioctl_download(ioctl_download),
.ioctl_index(ioctl_index),
.ioctl_wr(ioctl_wr),
.ioctl_addr(ioctl_addr),
.ioctl_dout(ioctl_dout),
.ioctl_wait(ioctl_wait),
.ps2_key(ps2_key),
.ps2_mouse(ps2_mouse)
);

///////////////////////   CLOCKS   ///////////////////////////////
wire clk_sys;
wire pll_locked;

pll pll
(
.refclk(CLK_50M),
.rst(0),
.outclk_0(clk_sys), // 50.000 MHz
.locked(pll_locked)
);

reg ce_pix;
always @(posedge clk_sys) ce_pix <= ~ce_pix; // 25.000 MHz pixel/CPU clock

assign CLK_VIDEO = clk_sys;
assign CE_PIXEL  = ce_pix;

reg [6:0] rst_stretch = 7'd0;
reg [5:0] nmi_stretch = 6'd0;
reg       prev_osd_rst = 1'b0;
reg       prev_osd_nmi = 1'b0;

wire ctrl_del_rst;
wire raw_reset_req = RESET | status[0] | status[2] | buttons[1] | ioctl_download |
                     !bootrom_loaded | bootrom_req;
reg [2:0] rst_sync_sys;
always @(posedge clk_sys) begin
    rst_sync_sys <= {rst_sync_sys[1:0], raw_reset_req};
end
wire raw_rst = ctrl_del_rst | rst_sync_sys[2] | ~pll_locked;
wire raw_nmi = buttons[0] | status[4];

always @(posedge clk_sys) begin
    prev_osd_rst <= raw_rst;
    prev_osd_nmi <= raw_nmi;
    if (raw_rst) rst_stretch <= 7'd127;
    else if (ce_pix && rst_stretch != 7'd0) rst_stretch <= rst_stretch - 7'd1;

    if (raw_nmi && !prev_osd_nmi) nmi_stretch <= 6'd63;
    else if (ce_pix && nmi_stretch != 6'd0) nmi_stretch <= nmi_stretch - 6'd1;
end

wire sys_reset  = (rst_stretch != 7'd0) || (ioctl_download && (ioctl_index[5:0] == 6'd0));
wire nmi_active = (nmi_stretch != 6'd0);

///////////////////////   CPU & MEMORY BUS   /////////////////////
wire cpu_nReset = !sys_reset;

// 1-wait-state bus cycle at 25 MHz for synchronous M10K BRAM
reg cpu_phase;
always @(posedge clk_sys) begin
	if (!cpu_nReset) cpu_phase <= 1'b0;
	else if (ce_pix) cpu_phase <= ~cpu_phase;
end
wire cpu_clkena = ce_pix;

wire [31:0] cpu_addr;
wire [15:0] cpu_dout;
wire        cpu_nWr;
wire        cpu_nUDS;
wire        cpu_nLDS;
wire  [1:0] cpu_busstate;

wire sel_rom   = (cpu_addr[23:0] < 24'h020000); // 0x000000..0x01FFFF (128KB, served from DDR)
wire sel_vram  = (cpu_addr[23:0] >= 24'h120000) && (cpu_addr[23:0] < 24'h16B000);
wire sel_sram = ((cpu_addr[23:0] >= 24'h100000) && (cpu_addr[23:0] < 24'h120000)) ||
                ((cpu_addr[23:0] >= 24'h1F8000) && (cpu_addr[23:0] < 24'h200000)); // Full 64KB .data/.bss + 32KB Stack!
wire sel_io  = (cpu_addr[23:16] == 8'hF0); // 0xF00000..0xF0FFFF

wire cpu_write = (cpu_busstate == 2'b11) && (!cpu_nWr);
wire cpu_read  = (cpu_busstate == 2'b00) || (cpu_busstate == 2'b10);

wire [15:0] sram_dout;
wire [23:0] eff_sram_a = (dma_busy && !dma_src_is_ddr && !dma_src_is_rom) ? dma_src[23:0] : cpu_addr[23:0];
wire [16:0] sram_waddr = eff_sram_a[19] ? {3'b100, eff_sram_a[14:1]} : {1'b0, eff_sram_a[16:1]};
sysmem_68 u_sram (
        .clk(clk_sys),
        .cpu_we_hi(cpu_clkena && sel_sram && cpu_write && !cpu_nUDS),
        .cpu_we_lo(cpu_clkena && sel_sram && cpu_write && !cpu_nLDS),
        .cpu_addr(sram_waddr),
        .cpu_din(cpu_dout),
        .cpu_dout(sram_dout)
);

// Честные 640x480 16 цветов (307200 пикселей = 153600 байт, 1-к-1 без потерь)
wire        dma_vram_we   = dma_wr_pulse && dma_dst_is_vram;
wire [23:0] eff_vram_addr = dma_vram_we ? dma_dst[23:0] : cpu_addr[23:0];
wire [15:0] eff_vram_dout = dma_vram_we ? dma_wr_word   : cpu_dout;
wire        eff_vram_uds  = dma_vram_we ? ((dma_mode[7:0] == 8'd2) ? 1'b1 : !dma_dst[0]) : !cpu_nUDS;
wire        eff_vram_lds  = dma_vram_we ? ((dma_mode[7:0] == 8'd2) ? 1'b1 :  dma_dst[0]) : !cpu_nLDS;
wire [18:0] vram_lin640   = eff_vram_addr[18:0] - 19'h20000;
wire [16:0] vram_word_idx = vram_lin640[18:2];
wire        vram_wr_en    = dma_vram_we || (cpu_clkena && sel_vram && cpu_write && (!cpu_nUDS || !cpu_nLDS));
wire [3:0]  vram_we_nib   = !vram_wr_en ? 4'b0000 :
                            (vram_lin640[1] == 1'b0) ? {2'b00, eff_vram_lds, eff_vram_uds} :
                                                       {eff_vram_lds, eff_vram_uds, 2'b00};
wire [15:0] vram_din_nib  = {eff_vram_dout[11:8], eff_vram_dout[3:0], eff_vram_dout[11:8], eff_vram_dout[3:0]};
wire [18:0] vid_addr;
wire  [7:0] vid_dout;
wire [15:0] vram_cpu_raw;
wire [15:0] vram_cpu_dout = (vram_lin640[1] == 1'b0) ? {4'd0, vram_cpu_raw[15:12], 4'd0, vram_cpu_raw[11:8]} :
                                                       {4'd0, vram_cpu_raw[7:4],   4'd0, vram_cpu_raw[3:0]};

vram_68 u_vram (
        .clk(clk_sys),
        .cpu_addr(vram_word_idx),
        .cpu_din(vram_din_nib),
        .cpu_we_nib(vram_we_nib),
        .cpu_dout(vram_cpu_raw),
        .vid_addr(vid_addr),
        .vid_dout(vid_dout)
);
wire sel_txt = (cpu_addr[23:16] == 8'hF1) && (cpu_addr[15:1] < 15'd4096);
wire [15:0] txt_dout;
wire [15:0] ram_dout = sel_txt ? txt_dout : (sel_vram ? vram_cpu_dout : sram_dout);

///////////////////////   I/O & PERIPHERALS   ////////////////////
reg [7:0] border_col;
reg [2:0] text_mode;
reg [9:0] scroll_x;
reg [8:0] scroll_y;
reg [7:0] cfg_video;
always @(posedge clk_sys) begin
    if (!cpu_nReset) begin text_mode <= 3'd0; scroll_x <= 10'd0; scroll_y <= 9'd0; cfg_video <= 8'd0; end
    else if (cpu_clkena && sel_io && cpu_write) begin
        if (cpu_addr[15:1] == 15'h0003 && !cpu_nLDS) text_mode <= cpu_dout[2:0];
        if (cpu_addr[15:1] == 15'h0004) scroll_x <= cpu_dout[9:0];
        if (cpu_addr[15:1] == 15'h0005) scroll_y <= cpu_dout[8:0];
        if (cpu_addr[15:1] == 15'h049A && !cpu_nUDS) cfg_video <= cpu_dout[15:8];
    end
end
wire [31:0] frame_cnt;

wire kbd_pop = cpu_clkena && !dma_busy && sel_io && cpu_read && (cpu_addr[15:1] == 15'h0480) && !cpu_nUDS;
wire [7:0] kbd_byte;

kbd_68 u_kbd (
.clk(clk_sys),
.reset(!cpu_nReset),
.ps2_key(ps2_key),
    .joy_in(joystick_0),
    .ctrl_del_rst(ctrl_del_rst),
.rd_pop(kbd_pop),
.key_out(kbd_byte)
);

// Full 11-button 8BitDo M30 mapping (A,B,C,Start,X,Y,Z,Select,L,R,Home)
wire [15:0] joy1_word = {
1'b0,
joystick_0[14], // 14: Home
joystick_0[11], // 13: R
joystick_0[10], // 12: L
joystick_0[13], // 11: Select
joystick_0[9],  // 10: Z
joystick_0[8],  // 9:  Y
joystick_0[7],  // 8:  X
joystick_0[12], // 7:  Start
joystick_0[6],  // 6:  C
joystick_0[5],  // 5:  B
joystick_0[4],  // 4:  A
joystick_0[0],  // 3:  Right
joystick_0[1],  // 2:  Left
joystick_0[2],  // 1:  Down
joystick_0[3]   // 0:  Up
};

wire [15:0] joy2_word = {
1'b0,
joystick_1[14], joystick_1[11], joystick_1[10], joystick_1[13],
joystick_1[9],  joystick_1[8],  joystick_1[7],  joystick_1[12],
joystick_1[6],  joystick_1[5],  joystick_1[4],
joystick_1[0],  joystick_1[1],  joystick_1[2],  joystick_1[3]
};

// Palette RAM writes (0xF00100..0xF004FF)
wire is_pal_range = sel_io && (cpu_addr[15:0] >= 16'h0100) && (cpu_addr[15:0] < 16'h0500);
reg        pal_we;
reg  [9:0] pal_addr;
reg  [7:0] pal_din;
reg        pal_lo_pend;
reg  [7:0] pal_lo_data;
reg  [9:0] pal_lo_addr_r;
(* ramstyle = "MLAB" *) reg [7:0] pal_shadow [0:1023];

always @(posedge clk_sys) begin
pal_we      <= 1'b0;
pal_lo_pend <= 1'b0;
if (!cpu_nReset) begin
border_col <= 8'd1;
pal_addr   <= 10'd0;
pal_din    <= 8'd0;
end else if (pal_lo_pend) begin
pal_we   <= 1'b1;
pal_addr <= pal_lo_addr_r;
pal_din  <= pal_lo_data;
pal_shadow[pal_lo_addr_r] <= pal_lo_data;
end else if (cpu_clkena && sel_io && cpu_write) begin
if (cpu_addr[15:1] == 15'h0002 && !cpu_nUDS) begin
border_col <= cpu_dout[15:8];
end
if (is_pal_range) begin
if (!cpu_nUDS) begin
pal_we   <= 1'b1;
pal_addr <= {cpu_addr[15:1], 1'b0} - 10'h100;
pal_din  <= cpu_dout[15:8];
pal_shadow[{cpu_addr[15:1], 1'b0} - 10'h100] <= cpu_dout[15:8];
end
if (!cpu_nLDS) begin
pal_lo_pend   <= 1'b1;
pal_lo_addr_r <= {cpu_addr[15:1], 1'b1} - 10'h100;
pal_lo_data   <= cpu_dout[7:0];
end
end
end
end

reg [9:0] mouse_x_reg;
reg [8:0] mouse_y_reg;
reg [2:0] mouse_btn_reg;
reg       prev_m_stb;
wire signed [10:0] next_mx = $signed({1'b0, mouse_x_reg}) + $signed({ps2_mouse[4], ps2_mouse[15:8]});
wire signed [9:0]  next_my = $signed({1'b0, mouse_y_reg}) - $signed({ps2_mouse[5], ps2_mouse[23:16]});

always @(posedge clk_sys) begin
    if (!cpu_nReset) begin
        mouse_x_reg <= 10'd320; mouse_y_reg <= 9'd240; mouse_btn_reg <= 3'd0; prev_m_stb <= 1'b0;
    end else if (ps2_mouse[24] != prev_m_stb) begin
        prev_m_stb <= ps2_mouse[24];
        mouse_btn_reg <= ps2_mouse[2:0];
        mouse_x_reg <= (next_mx < 0) ? 10'd0 : (next_mx > 639) ? 10'd639 : next_mx[9:0];
        mouse_y_reg <= (next_my < 0) ? 9'd0  : (next_my > 479) ? 9'd479  : next_my[8:0];
    end
end

reg [15:0] io_dout;
always @(*) begin
io_dout = 16'h0000;
case (cpu_addr[15:1])
15'h0004: io_dout = frame_cnt[31:16]; // 0xF00008 high
15'h0005: io_dout = frame_cnt[15:0];  // 0xF0000A low
                15'h000F: io_dout = {14'd0, status[6], dma_busy}; // 0xF0001E DMA_BUSY
                15'h0010: io_dout = {15'd0, kbd_has_data}; // 0xF00020 KBD_STATUS
                15'h0011: io_dout = kbd_has_data ? ps2_raw_fifo[ps2_rd_ptr] : 16'h0000; // 0xF00022 KBD_DATA
                15'h0012: io_dout = kbd_has_data ? ps2_raw_fifo[ps2_rd_ptr] : 16'h0000; // 0xF00024 KBD_DATA_ALT
                15'h0018: io_dout = joy0_sync_2;      // 0xF00030 JOY0_SYNC
15'h0480: io_dout = {kbd_byte, 5'd0, mouse_btn_reg}; // 0xF00900 KEY_IN + 0xF00901 MOUSE_BTN
15'h0482: io_dout = {6'd0, mouse_x_reg}; // 0xF00904 MOUSE_X
15'h0483: io_dout = {7'd0, mouse_y_reg}; // 0xF00906 MOUSE_Y
15'h048C: io_dout = osd_f2_has_len ? osd_f2_len_reg[31:16] : ext_len_reg[31:16];
15'h048D: io_dout = osd_f2_has_len ? osd_f2_len_reg[15:0] : ext_len_reg[15:0];
15'h048E: io_dout = ext_busy ? 16'h0001 : ext_cmd_reg;
15'h0481: io_dout = {joy0_sync_2[11], joy0_sync_2[7], joy0_sync_2[5], joy0_sync_2[4], joy0_sync_2[3], joy0_sync_2[2], joy0_sync_2[1], joy0_sync_2[0], 8'h00}; // 0xF00902 SMB_PAD
15'h0498: io_dout = joy0_sync_2;
15'h04AA: io_dout = {8'd0, 3'b101, rom_from_sd, 2'd0, sd_disk_mounted, (sd_disk_rd_req | sd_disk_wr_req)}; // 0xF00954 SD_CTRL // 0xF00930 JOY1_IN (CDC synced)         // 0xF00930 JOY1
15'h0499: io_dout = joy2_sync_2;         // 0xF00932 JOY2
15'h049A: io_dout = {cfg_video, 8'h00}; // 0xF00934..0xF00935
15'h049B: io_dout = 16'h0000;          // 0xF00936..0xF00937
default: io_dout = is_pal_range ? {pal_shadow[{cpu_addr[15:1], 1'b0} - 10'h100], pal_shadow[{cpu_addr[15:1], 1'b1} - 10'h100]} : (ext_buf_cpu_sel ? ext_buf_cpu_q : (sd_cpu_buf_sel ? sd_cpu_buf_q : 16'h0000));
endcase
end


// =========================================================================
// DDR3 (0x200000..0x4FFFFF), OSD F2 Loader (index=2), File I/O & Beeper
// =========================================================================
wire        sel_ddr       = (cpu_addr[23:0] >= 24'h170000) && (cpu_addr[23:0] < 24'h600000) && !((cpu_addr[23:0] >= 24'h1F8000) && (cpu_addr[23:0] < 24'h200000));
wire        osd_f2_active = ioctl_download && (ioctl_index[5:0] == 6'd2);
reg  [7:0]  osd_f2_hi;
reg         osd_f2_we;
reg  [21:0] osd_f2_addr;
reg  [15:0] osd_f2_data;
reg  [31:0] file_name_ptr, file_buf_ptr, file_len_reg;
reg  [7:0]  file_cmd_reg, disk_dev_reg;

reg  [15:0] beep_freq, beep_len;
reg  [19:0] beep_cnt;
reg  [15:0] beep_ms_cnt;
reg         beep_out;

wire        ddr_cpu_ready;
wire [15:0] ddr_cpu_dout;
wire        ddram_cpu_idle;
reg         bootrom_inflight;
wire        ddr_bus_req = (((sel_ddr && (cpu_read || cpu_write)) ||
                            (sel_rom && cpu_read && bootrom_loaded)) &&
                           !dma_busy && !osd_f2_active && !bootrom_req);
reg ddr_ready_latched;
always @(posedge clk_sys) begin
    if (!cpu_nReset) ddr_ready_latched <= 1'b0;
    else if (ddr_cpu_ready) ddr_ready_latched <= 1'b1;
    else if (cpu_clkena && !ddr_wait) ddr_ready_latched <= 1'b0;
end
wire        ddr_wait    = ddr_bus_req && !ddr_ready_latched;

// The loader may start while the DDR controller is still finishing an older
// CPU transaction.  Only a completion belonging to the loader is allowed to
// clear its pending word.
always @(posedge clk_sys) begin
    if (!pll_locked)
        bootrom_inflight <= 1'b0;
    else if (bootrom_req && ddram_cpu_idle && !bootrom_inflight)
        bootrom_inflight <= 1'b1;
    else if (ddr_cpu_ready)
        bootrom_inflight <= 1'b0;
end

always @(posedge clk_sys) begin
    osd_f2_we <= 1'b0;
    if (!cpu_nReset) begin
        osd_f2_addr  <= 22'h100000;
        osd_f2_len_reg <= 32'd0;
        osd_f2_has_len <= 1'b0;
        osd_f2_clear_d <= 1'b0;
                beep_freq    <= 16'd0;
        beep_len     <= 16'd0;
        beep_cnt     <= 20'd0;
        beep_ms_cnt  <= 16'd0;
        beep_out     <= 1'b0;
    end else begin
        osd_f2_clear_d <= ext_busy;
        if (ext_busy && !osd_f2_clear_d) osd_f2_has_len <= 1'b0;
        if (osd_f2_active && ioctl_wr) begin
            if (!ioctl_addr[0]) begin
                osd_f2_hi <= ioctl_dout;
            end else begin
                osd_f2_we    <= 1'b1;
                osd_f2_addr  <= 22'h0A0100 + {ioctl_addr[21:1], 1'b0};
                osd_f2_data  <= {osd_f2_hi, ioctl_dout};
                osd_f2_len_reg <= {10'd0, ioctl_addr[21:0]} + 32'd1;
                osd_f2_has_len <= 1'b1;
            end
        end

        if (cpu_clkena && sel_io && cpu_write) begin
            case (cpu_addr[15:1])
                15'h0380: begin
                    if (!cpu_nUDS) beep_freq[15:8] <= cpu_dout[15:8];
                    if (!cpu_nLDS) beep_freq[7:0]  <= cpu_dout[7:0];
                end
                15'h0381: begin
                    if (!cpu_nUDS) beep_len[15:8] <= cpu_dout[15:8];
                    if (!cpu_nLDS) beep_len[7:0]  <= cpu_dout[7:0];
                    beep_ms_cnt <= 16'd0;
                end

            endcase
        end

        if (beep_len != 16'd0 && beep_freq != 16'd0) begin
            if (beep_ms_cnt >= 16'd50000) begin
                beep_ms_cnt <= 16'd0;
                beep_len    <= beep_len - 16'd1;
            end else begin
                beep_ms_cnt <= beep_ms_cnt + 16'd1;
            end
            if (beep_cnt >= {beep_freq, 4'd0}) begin
                beep_cnt <= 20'd0;
                beep_out <= ~beep_out;
            end else begin
                beep_cnt <= beep_cnt + 20'd1;
            end
        end else begin
            beep_out <= 1'b0;
        end
    end
end


// --- [PATCH] VBlank IRQ Latch + IACK Auto-Clear ---
wire [2:0] cpu_fc;
wire       cpu_iack   = (cpu_addr[23:4] == 20'hFFFFF) && cpu_read;
wire       vbl_ack_rd = cpu_clkena && sel_io && cpu_read && (cpu_addr[15:1] == 15'h0004);
reg        vbl_d1, vbl_d2, vblank_irq_latch;

always @(posedge clk_sys) begin
    if (!cpu_nReset) begin
        vbl_d1 <= 1'b0;
        vbl_d2 <= 1'b0;
        vblank_irq_latch <= 1'b0;
    end else begin
        vbl_d1 <= VGA_VS;
        vbl_d2 <= vbl_d1;
        if (!vbl_d1 && vbl_d2)
            vblank_irq_latch <= 1'b1;
        else if ((cpu_iack && cpu_clkena) || vbl_ack_rd)
            vblank_irq_latch <= 1'b0;
    end
end

// --- [PATCH] PS/2 CDC FIFO (0xF00020..0xF00024) & Joy Sync (0xF00030) ---
reg [2:0] ps2_tog_sync;
always @(posedge clk_sys) begin
    if (!cpu_nReset)
        ps2_tog_sync <= 3'd0;
    else if (ce_pix)
        ps2_tog_sync <= {ps2_tog_sync[1:0], ps2_key[10]};
end
wire ps2_new_event = ce_pix && (ps2_tog_sync[2] != ps2_tog_sync[1]);

reg [15:0] ps2_raw_fifo [0:15];
reg [3:0]  ps2_wr_ptr, ps2_rd_ptr;
wire       kbd_has_data = (ps2_wr_ptr != ps2_rd_ptr);
wire       ps2_fifo_pop = cpu_clkena && sel_io && cpu_read &&
                          (cpu_addr[15:1] == 15'h0011 || cpu_addr[15:1] == 15'h0012);

always @(posedge clk_sys) begin
    if (!cpu_nReset) begin
        ps2_wr_ptr <= 4'd0;
        ps2_rd_ptr <= 4'd0;
    end else begin
        if (ps2_new_event && ((ps2_wr_ptr + 4'd1) != ps2_rd_ptr)) begin
            ps2_raw_fifo[ps2_wr_ptr] <= {5'd0, ps2_key[10:0]};
            ps2_wr_ptr <= ps2_wr_ptr + 4'd1;
        end
        if (ps2_fifo_pop && kbd_has_data) begin
            ps2_rd_ptr <= ps2_rd_ptr + 4'd1;
        end
    end
end

reg [15:0] joy0_sync_1, joy0_sync_2;
reg [15:0] joy2_sync_1, joy2_sync_2;
always @(posedge clk_sys) begin
    if (ce_pix) begin
        joy0_sync_1 <= joy1_word;
        joy0_sync_2 <= joy0_sync_1;
        joy2_sync_1 <= joy2_word;
        joy2_sync_2 <= joy2_sync_1;
    end
end

// --- [PATCH] Full 32-bit Hardware DMA (0xF00010..0xF0001F) & OAM (0xF00500..0xF02FFF) ---
wire        cursor_en_reg;
wire [3:0]  spr_pixel_w;
wire        spr_active_w;
wire [9:0]  vid_hcnt, vid_vcnt;

reg [31:0]  dma_src;
reg [31:0]  dma_dst;
reg [31:0]  dma_len;
reg [15:0]  dma_mode;
reg         dma_busy;
reg [2:0]   dma_st;
reg [15:0]  dma_rd_buf;
reg         dma_ddr_req;

localparam DMA_IDLE   = 3'd0,
           DMA_RD_REQ = 3'd1,
           DMA_RD_WT  = 3'd2,
           DMA_WR_DO  = 3'd3;

wire dma_src_is_ddr  = (dma_src[23:0] >= 24'h170000) && (dma_src[23:0] < 24'h600000) &&
                       !((dma_src[23:0] >= 24'h1F8000) && (dma_src[23:0] < 24'h200000));
wire dma_src_is_rom  = (dma_src[23:0] < 24'h020000);
wire dma_src_is_ddram = dma_src_is_ddr || dma_src_is_rom;
wire dma_dst_is_vram = (dma_dst[23:0] >= 24'h120000) && (dma_dst[23:0] < 24'h16B000);
wire dma_dst_is_oam  = (dma_dst[23:8] == 16'hF005 || dma_dst[23:8] == 16'hF006);
wire dma_dst_is_pat  = (dma_dst[23:13] == 11'h781);

always @(posedge clk_sys) begin
    if (!cpu_nReset) begin
        dma_src     <= 32'd0;
        dma_dst     <= 32'd0;
        dma_len     <= 32'd0;
        dma_mode    <= 16'd0;
        dma_busy    <= 1'b0;
        dma_st      <= DMA_IDLE;
        dma_rd_buf  <= 16'd0;
        dma_ddr_req <= 1'b0;
    end else begin
        if (cpu_clkena && sel_io && cpu_write) begin
            case (cpu_addr[15:1])
                15'h0008: begin
                    if (!cpu_nUDS) dma_src[31:24] <= cpu_dout[15:8];
                    if (!cpu_nLDS) dma_src[23:16] <= cpu_dout[7:0];
                end
                15'h0009: begin
                    if (!cpu_nUDS) dma_src[15:8]  <= cpu_dout[15:8];
                    if (!cpu_nLDS) dma_src[7:0]   <= cpu_dout[7:0];
                end
                15'h000A: begin
                    if (!cpu_nUDS) dma_dst[31:24] <= cpu_dout[15:8];
                    if (!cpu_nLDS) dma_dst[23:16] <= cpu_dout[7:0];
                end
                15'h000B: begin
                    if (!cpu_nUDS) dma_dst[15:8]  <= cpu_dout[15:8];
                    if (!cpu_nLDS) dma_dst[7:0]   <= cpu_dout[7:0];
                end
                15'h000C: begin
                    if (!cpu_nUDS) dma_len[31:24] <= cpu_dout[15:8];
                    if (!cpu_nLDS) dma_len[23:16] <= cpu_dout[7:0];
                end
                15'h000D: begin
                    if (!cpu_nUDS) dma_len[15:8]  <= cpu_dout[15:8];
                    if (!cpu_nLDS) dma_len[7:0]   <= cpu_dout[7:0];
                end
                15'h000E: begin
                    if (!cpu_nUDS) dma_mode[15:8] <= cpu_dout[15:8];
                    if (!cpu_nLDS) dma_mode[7:0]  <= cpu_dout[7:0];
                end
                15'h000F: begin
                    if ((!cpu_nUDS && cpu_dout[15:8] != 8'd0) || (!cpu_nLDS && cpu_dout[7:0] != 8'd0)) begin
                        if (!cpu_nLDS && cpu_dout[7:0] == 8'd1) begin
                            dma_src[7:0] <= dma_mode[15:8];
                            dma_mode     <= 16'd1;
                        end else if (!cpu_nLDS && cpu_dout[7:0] == 8'd2) begin
                            dma_mode     <= 16'd0;
                        end
                        if (dma_len != 32'd0) begin
                            dma_busy <= 1'b1;
                            dma_st   <= DMA_RD_REQ;
                        end
                    end
                end
            endcase
        end else if (dma_busy) begin
            case (dma_st)
                DMA_RD_REQ: begin
                    if (dma_len == 32'd0) begin
                        dma_busy    <= 1'b0;
                        dma_ddr_req <= 1'b0;
                        dma_st      <= DMA_IDLE;
                    end else if (dma_mode[7:0] == 8'd1) begin
                        dma_rd_buf <= {dma_src[7:0], dma_src[7:0]};
                        dma_st     <= DMA_WR_DO;
                    end else if (dma_src_is_ddram) begin
                        dma_ddr_req <= 1'b1;
                        dma_st      <= DMA_RD_WT;
                    end else begin
                        dma_st      <= DMA_RD_WT;
                    end
                end
                DMA_RD_WT: begin
                    if (dma_src_is_ddram) begin
                        if (ddr_cpu_ready) begin
                            dma_ddr_req <= 1'b0;
                            dma_rd_buf  <= ddr_cpu_dout;
                            dma_st      <= DMA_WR_DO;
                        end
                    end else begin
                        dma_rd_buf <= sram_dout;
                        dma_st     <= DMA_WR_DO;
                    end
                end
                DMA_WR_DO: begin
                    if (dma_mode[7:0] == 8'd2 && dma_len >= 32'd2) begin
                        dma_src <= dma_src + 32'd2;
                        dma_dst <= dma_dst + 32'd2;
                        dma_len <= dma_len - 32'd2;
                    end else begin
                        if (dma_mode[7:0] != 8'd1) dma_src <= dma_src + 32'd1;
                        dma_dst <= dma_dst + 32'd1;
                        dma_len <= dma_len - 32'd1;
                    end
                    dma_st <= DMA_RD_REQ;
                end
                default: dma_st <= DMA_IDLE;
            endcase
        end
    end
end

wire [7:0]  dma_cur_byte = dma_src[0] ? dma_rd_buf[7:0] : dma_rd_buf[15:8];
wire [15:0] dma_wr_word  = (dma_mode[7:0] == 8'd2) ? dma_rd_buf : {dma_cur_byte, dma_cur_byte};
wire        dma_wr_pulse = dma_busy && (dma_st == DMA_WR_DO);

ddram_68 u_ddram (
    .clk             (clk_sys),
    .reset           (!pll_locked),
    .cpu_req         (osd_f2_we ? 1'b1 :
                      bootrom_req ? 1'b1 :
                      dma_ddr_req ? 1'b1 :
                      (ddr_bus_req && !ddr_ready_latched)),
    .cpu_wr          (osd_f2_we ? 1'b1 :
                      bootrom_req ? 1'b1 :
                      dma_ddr_req ? 1'b0 :
                      cpu_write),
    .cpu_addr        (osd_f2_we ? {1'b0, osd_f2_addr} :
                      bootrom_req ? bootrom_addr :
                      dma_ddr_req ? (dma_src_is_rom ? {6'd0, dma_src[16:0]} :
                                                       (dma_src[22:0] - 23'h100000)) :
                      sel_rom ? {6'd0, cpu_addr[16:0]} :
                                (cpu_addr[22:0] - 23'h100000)),
    .cpu_din         (osd_f2_we ? osd_f2_data :
                      bootrom_req ? bootrom_din : cpu_dout),
    .cpu_uds         (osd_f2_we || bootrom_req ? 1'b1 : !cpu_nUDS),
    .cpu_lds         (osd_f2_we || bootrom_req ? 1'b1 : !cpu_nLDS),
    .cpu_dout        (ddr_cpu_dout),
    .cpu_ready       (ddr_cpu_ready),
    .cpu_idle        (ddram_cpu_idle),
    .vid_line_start  (1'b0),
    .vid_y           (9'd0),
    .vid_x           (10'd0),
    .vid_pix         (),
    .DDRAM_CLK       (DDRAM_CLK),
    .DDRAM_BUSY      (DDRAM_BUSY),
    .DDRAM_BURSTCNT  (DDRAM_BURSTCNT),
    .DDRAM_ADDR      (DDRAM_ADDR),
    .DDRAM_DOUT      (DDRAM_DOUT),
    .DDRAM_DOUT_READY(DDRAM_DOUT_READY),
    .DDRAM_RD        (DDRAM_RD),
    .DDRAM_DIN       (DDRAM_DIN),
    .DDRAM_BE        (DDRAM_BE),
    .DDRAM_WE        (DDRAM_WE)
);

bootrom_ddr u_bootrom (
    .clk             (clk_sys),
    .reset           (!pll_locked),
    .ioctl_download  (ioctl_download),
    .ioctl_index     (ioctl_index),
    .ioctl_wr        (ioctl_wr),
    .ioctl_addr      (ioctl_addr),
    .ioctl_dout      (ioctl_dout),
    .mem_ready       (ddr_cpu_ready && bootrom_inflight),
    .ioctl_wait      (bootrom_wait),
    .rom_loaded      (bootrom_loaded),
    .rom_from_sd     (rom_from_sd),
    .mem_req         (bootrom_req),
    .mem_addr        (bootrom_addr),
    .mem_din         (bootrom_din)
);

// Pause the host ROM upload while the PLL/DDR path is not usable.  After
// reset is released, the boot ROM is held in DDR and the CPU runs from it.
assign ioctl_wait = bootrom_wait || !pll_locked;

wire [15:0] cpu_din = (sel_rom || sel_ddr) ? ddr_cpu_dout :
                      (sel_sram || sel_vram || sel_txt) ? ram_dout :
                      sel_io  ? io_dout  : 16'hFFFF;

TG68KdotC_Kernel #(
	.SR_Read(0),
	.VBR_Stackframe(0),
	.extAddr_Mode(0),
	.MUL_Mode(0),
	.DIV_Mode(0),
	.BitField(0),
	.BarrelShifter(0),
	.MUL_Hardware(1)
) u_cpu (
.clk(clk_sys),
.nReset(cpu_nReset),
.clkena_in(cpu_clkena && !ddr_wait && !dma_busy && !osd_f2_active),
.data_in(cpu_din),
.IPL(nmi_active ? 3'b000 : (vblank_irq_latch ? 3'b001 : 3'b111)),
.IPL_autovector(1'b1),
.berr(1'b0),
.CPU(2'b00),
.addr_out(cpu_addr),
.data_write(cpu_dout),
.nWr(cpu_nWr),
.nUDS(cpu_nUDS),
.nLDS(cpu_nLDS),
.busstate(cpu_busstate)
);

///////////////////////   VIDEO OUTPUT   /////////////////////////
reg diag_cpu_stepped, diag_vram_wrote, diag_input_seen;
always @(posedge clk_sys) begin
	if (!cpu_nReset) begin
		diag_cpu_stepped <= 1'b0;
		diag_vram_wrote  <= 1'b0;
		diag_input_seen  <= 1'b0;
	end else begin
		if (cpu_addr[23:1] != 23'd0) diag_cpu_stepped <= 1'b1;
		if (cpu_clkena && sel_vram && cpu_write) diag_vram_wrote <= 1'b1;
		if (sel_io && cpu_write) diag_input_seen <= 1'b1;
	end
end
wire [3:0] dbg_leds = {diag_input_seen, diag_vram_wrote, diag_cpu_stepped, cpu_nReset};

wire [8:0]  osd_log_addr;
wire [10:0] log_rd_word = sd_wr ? {sd_lba[2:0], sd_buff_addr[8:1]} : {2'd0, osd_log_addr};
wire [15:0] log_rd_data;
wire [10:0] log_count;
wire [15:0] unmapped_cnt;
wire [15:0] exception_cnt;

assign sd_buff_din = sd_buff_addr[0] ? log_rd_data[7:0] : log_rd_data[15:8];

trace_log_68 u_trace (
	.clk(clk_sys),
	.reset(!cpu_nReset),
	.cpu_valid(cpu_clkena && (cpu_read || cpu_write)),
	.cpu_write(cpu_write),
	.cpu_addr(cpu_addr[23:0]),
	.cpu_data(cpu_write ? cpu_dout : cpu_din),
	.region_mask({sel_io, sel_vram, sel_sram, sel_rom}),
	.rd_word_addr(log_rd_word),
	.rd_word_data(log_rd_data),
	.log_count(log_count),
	.unmapped_cnt(unmapped_cnt),
	.exception_cnt(exception_cnt)
);


wire oam_wr_en = (cpu_clkena && sel_io && cpu_write && (cpu_addr[15:8] == 8'h05 || cpu_addr[15:8] == 8'h06)) ||
                 (dma_wr_pulse && dma_dst_is_oam);
wire [8:0]  oam_wr_addr = (dma_wr_pulse && dma_dst_is_oam) ? dma_dst[8:0] : cpu_addr[8:0];
wire [15:0] oam_wr_data = (dma_wr_pulse && dma_dst_is_oam) ? dma_wr_word  : cpu_dout;
wire [1:0]  oam_wr_be   = (dma_wr_pulse && dma_dst_is_oam) ? ((dma_mode[7:0] == 8'd2) ? 2'b11 : {!dma_dst[0], dma_dst[0]}) : {~cpu_nUDS, ~cpu_nLDS};

wire pat_wr_en = (cpu_clkena && sel_io && cpu_write && (cpu_addr[15:13] == 3'b001)) ||
                 (dma_wr_pulse && dma_dst_is_pat);
wire [12:0] pat_wr_addr = (dma_wr_pulse && dma_dst_is_pat) ? dma_dst[12:0] : cpu_addr[12:0];
wire [15:0] pat_wr_data = (dma_wr_pulse && dma_dst_is_pat) ? dma_wr_word   : cpu_dout;
wire [1:0]  pat_wr_be   = (dma_wr_pulse && dma_dst_is_pat) ? ((dma_mode[7:0] == 8'd2) ? 2'b11 : {!dma_dst[0], dma_dst[0]}) : {~cpu_nUDS, ~cpu_nLDS};

wire ddr_pat_we = cpu_clkena && sel_ddr && cpu_write && (cpu_addr[23:14] == 10'h078); // 0x1E0000..0x1E3FFF
wire spr_prio_w;
oam_sprites u_oam_sprites (
    .clk_sys     (clk_sys),
    .clk_pix     (ce_pix),
    .reset       (sys_reset),
    .oam_we      (oam_wr_en),
    .oam_addr    (oam_wr_addr),
    .oam_din     (oam_wr_data),
    .oam_be      (oam_wr_be),
    .pat_we      (pat_wr_en),
    .pat_addr    (pat_wr_addr),
    .pat_din     (pat_wr_data),
    .pat_be      (pat_wr_be),
    .ddr_pat_we  (ddr_pat_we),
    .ddr_pat_addr(cpu_addr[13:0]),
    .ddr_pat_din (cpu_dout),
    .ddr_pat_uds (!cpu_nUDS),
    .ddr_pat_lds (!cpu_nLDS),
    .mouse_x   (mouse_x_reg),
    .mouse_y   (mouse_y_reg),
    .cursor_en (cursor_en_reg),
    .hcnt      (vid_hcnt),
    .vcnt      (vid_vcnt),
    .spr_pixel (spr_pixel_w),
    .spr_active(spr_active_w),
    .spr_prio  (spr_prio_w)
);

video_68 u_video (
	.clk_sys(clk_sys),
	.cursor_x(mouse_x_reg),
	.cursor_y(mouse_y_reg),
	.cursor_en(cursor_en_reg),
	.spr_pixel(spr_pixel_w),
	.spr_active(spr_active_w),
	.hcnt_out(vid_hcnt),
	.vcnt_out(vid_vcnt),
	.dbg_leds(dbg_leds),
	.show_log(status[5]),
	.osd_log_addr(osd_log_addr),
	.osd_log_data(log_rd_data),
	.unmapped_cnt(unmapped_cnt),
	.exception_cnt(exception_cnt),
	.clk_pix(ce_pix),
	.reset(sys_reset),
	.border_col(border_col),
    .scroll_x(scroll_x),
    .scroll_y(scroll_y),
    .wide_scroll(cfg_video[3]),
    .text_mode(text_mode),
    .txt_we(cpu_clkena && sel_txt && cpu_write && (!cpu_nUDS || !cpu_nLDS)),
    .txt_addr(cpu_addr[12:1]),
    .txt_din(cpu_dout),
    .txt_be({!cpu_nUDS, !cpu_nLDS}),
    .txt_dout(txt_dout),
	.pal_we(pal_we),
	.pal_addr(pal_addr),
	.pal_din(pal_din),
	.vid_addr(vid_addr),
	.vid_dout(vid_dout),
	.hsync(VGA_HS),
	.vsync(VGA_VS),
	.de(VGA_DE),
	.r(VGA_R),
	.g(VGA_G),
	.b(VGA_B),
	.frame_cnt(frame_cnt)
);

endmodule
