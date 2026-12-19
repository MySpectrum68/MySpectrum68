`timescale 1ns/1ps
module sim_top (
    input  wire        clk_sys,
    input  wire        reset,
    output wire        ce_pix,
    output wire        hsync,
    output wire        vsync,
    output wire        de,
    output wire [7:0]  r,
    output wire [7:0]  g,
    output wire [7:0]  b
);
    reg ce_pix_r = 0;
    always @(posedge clk_sys) ce_pix_r <= ~ce_pix_r;
    assign ce_pix = ce_pix_r;

    reg [3:0] rst_cnt = 0;
    wire cpu_nReset = (rst_cnt == 4'd15);
    always @(posedge clk_sys) begin
        if (reset) rst_cnt <= 4'd0;
        else if (ce_pix && rst_cnt != 4'd15) rst_cnt <= rst_cnt + 4'd1;
    end

    reg cpu_phase = 0;
    always @(posedge clk_sys) begin
        if (!cpu_nReset) cpu_phase <= 1'b0;
        else if (ce_pix) cpu_phase <= ~cpu_phase;
    end
    wire cpu_clkena = ce_pix & cpu_phase;

    wire [31:0] cpu_addr;
    wire [15:0] cpu_dout;
    wire        cpu_nWr, cpu_nUDS, cpu_nLDS;
    wire  [1:0] cpu_busstate;

    wire sel_rom   = (cpu_addr[23:0] < 24'h018000);
    wire sel_vram  = (cpu_addr[23:0] >= 24'h120000) && (cpu_addr[23:0] < 24'h16B000);
    wire sel_sram  = ((cpu_addr[23:0] >= 24'h100000) && (cpu_addr[23:0] < 24'h120000)) ||
                     ((cpu_addr[23:0] >= 24'h1F8000) && (cpu_addr[23:0] < 24'h200000));
    wire sel_io    = (cpu_addr[23:16] == 8'hF0);
    wire cpu_write = (cpu_busstate == 2'b11) && (!cpu_nWr);

    wire [15:0] rom_dout;
    rom_68 u_rom (
        .clk(clk_sys), .addr(cpu_addr[16:1]), .dout(rom_dout),
        .wr_en(1'b0), .wr_addr(16'd0), .wr_din(16'd0)
    );

    wire [15:0] sram_dout;
    wire [16:0] sram_waddr = cpu_addr[19] ? {3'b100, cpu_addr[14:1]} : {1'b0, cpu_addr[16:1]};
    wire        sram_wr_en = cpu_clkena && sel_sram && cpu_write && (!cpu_nUDS || !cpu_nLDS);
    sysmem_68 u_sysmem (
        .clk(clk_sys), .addr(sram_waddr), .din(cpu_dout),
        .we_hi(sram_wr_en && !cpu_nUDS), .we_lo(sram_wr_en && !cpu_nLDS),
        .dout(sram_dout)
    );

    wire [18:0] vram_lin640   = cpu_addr[18:0] - 19'h20000;
    wire [27:0] vram_mul_y    = {9'd0, vram_lin640} * 28'd410;
    wire [8:0]  vram_y480_est = vram_mul_y[26:18];
    wire [18:0] vram_y640_est = {vram_y480_est, 9'd0} + {vram_y480_est, 7'd0};
    wire        vram_y_ovf    = (vram_lin640 >= (vram_y640_est + 19'd640));
    wire [8:0]  vram_y480     = vram_y_ovf ? (vram_y480_est + 9'd1) : vram_y480_est;
    wire [9:0]  vram_x640     = vram_y_ovf ? (vram_lin640 - vram_y640_est - 19'd640) : (vram_lin640 - vram_y640_est);
    wire [16:0] vram_addr_320 = ({9'd0, vram_y480[8:1]} * 17'd320) + {8'd0, vram_x640[9:1]};
    wire [7:0]  vram_cpu_byte = (!cpu_nUDS) ? cpu_dout[15:8] : cpu_dout[7:0];
    wire        vram_is_word  = (!cpu_nUDS && !cpu_nLDS);
    wire        vram_wr_en    = cpu_clkena && sel_vram && cpu_write && (!cpu_nUDS || !cpu_nLDS);
    wire        vram_we_hi    = vram_wr_en && (vram_is_word || (vram_x640[1] == 1'b0));
    wire        vram_we_lo    = vram_wr_en && (vram_is_word || (vram_x640[1] == 1'b1));
    wire [16:0] vid_addr;
    wire [7:0]  vid_dout, vram_cpu_dout;

    vram_68 u_vram (
        .clk_cpu(clk_sys), .cpu_addr(vram_addr_320), .cpu_din(vram_cpu_byte),
        .cpu_we_hi(vram_we_hi), .cpu_we_lo(vram_we_lo), .cpu_dout(vram_cpu_dout),
        .clk_vid(ce_pix), .vid_addr(vid_addr), .vid_dout(vid_dout)
    );

    reg [7:0] border_col = 8'd1;
    reg pal_we = 0; reg [9:0] pal_addr = 0; reg [7:0] pal_din = 0;
    wire is_pal_range = sel_io && (cpu_addr[15:0] >= 16'h0100) && (cpu_addr[15:0] < 16'h0500);
    always @(posedge clk_sys) begin
        pal_we <= 1'b0;
        if (!cpu_nReset) border_col <= 8'd1;
        else if (cpu_clkena && sel_io && cpu_write) begin
            if (cpu_addr[15:1] == 15'h0002 && !cpu_nUDS) border_col <= cpu_dout[15:8];
            if (is_pal_range) begin
                if (!cpu_nUDS) begin pal_we <= 1'b1; pal_addr <= {cpu_addr[15:1], 1'b0} - 10'h100; pal_din <= cpu_dout[15:8]; end
                else if (!cpu_nLDS) begin pal_we <= 1'b1; pal_addr <= {cpu_addr[15:1], 1'b1} - 10'h100; pal_din <= cpu_dout[7:0]; end
            end
        end
    end

    wire [15:0] ram_dout = sel_vram ? {vram_cpu_dout, vram_cpu_dout} : sram_dout;
    wire [15:0] cpu_din  = sel_rom ? rom_dout : (sel_sram || sel_vram) ? ram_dout : sel_io ? 16'h0000 : 16'hFFFF;

    TG68KdotC_Kernel #(.MUL_Hardware(1)) u_cpu (
        .clk(clk_sys), .nReset(cpu_nReset), .clkena_in(cpu_clkena), .data_in(cpu_din),
        .IPL(3'b111), .IPL_autovector(1'b0), .berr(1'b0), .CPU(2'b00),
        .addr_out(cpu_addr), .data_write(cpu_dout), .nWr(cpu_nWr), .nUDS(cpu_nUDS), .nLDS(cpu_nLDS), .busstate(cpu_busstate)
    );

    wire [8:0] osd_log_addr;
    wire [31:0] frame_cnt;
    video_68 u_video (
        .dbg_leds(4'b1111), .osd_log_addr(osd_log_addr), .osd_log_data(16'd0),
        .unmapped_cnt(16'd0), .exception_cnt(16'd0),
        .clk_pix(ce_pix), .reset(reset), .border_col(border_col),
        .pal_we(pal_we), .pal_addr(pal_addr), .pal_din(pal_din),
        .vid_addr(vid_addr), .vid_dout(vid_dout),
        .hsync(hsync), .vsync(vsync), .de(de), .r(r), .g(g), .b(b), .frame_cnt(frame_cnt)
    );
endmodule
