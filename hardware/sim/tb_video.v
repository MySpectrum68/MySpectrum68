`timescale 1ns/1ps
module tb_video;
    reg clk = 0;
    always #10 clk = ~clk;

    reg ce_pix = 0;
    always @(posedge clk) ce_pix <= ~ce_pix;

    reg reset = 1;
    reg [23:0] cpu_addr = 0;
    reg [15:0] cpu_dout = 0;
    reg cpu_write = 0, cpu_nUDS = 1, cpu_nLDS = 1;

    wire sel_vram = (cpu_addr[23:0] >= 24'h120000) && (cpu_addr[23:0] < 24'h16B000);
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
    wire        vram_wr_en    = sel_vram && cpu_write && (!cpu_nUDS || !cpu_nLDS);
    wire        vram_we_hi    = vram_wr_en && (vram_is_word || (vram_x640[1] == 1'b0));
    wire        vram_we_lo    = vram_wr_en && (vram_is_word || (vram_x640[1] == 1'b1));

    wire [16:0] vid_addr;
    wire [7:0]  vid_dout, vram_cpu_dout;
    vram_68 u_vram (
        .clk(clk), .cpu_addr(vram_addr_320), .cpu_din({vram_cpu_byte, vram_cpu_byte}),
        .cpu_we_hi(vram_we_hi), .cpu_we_lo(vram_we_lo), .cpu_dout(vram_cpu_dout),
         .vid_addr(vid_addr), .vid_dout(vid_dout)
    );

    wire [8:0] osd_log_addr;
    wire hsync, vsync, de;
    wire [7:0] r, g, b;
    wire [31:0] frame_cnt;

    video_68 u_video (
        .clk_pix(ce_pix), .reset(reset), .border_col(8'd7),
        .pal_we(1'b0), .pal_addr(10'd0), .pal_din(8'd0),
        .vid_addr(vid_addr), .vid_dout(vid_dout), .dbg_leds(4'b1111),
        .osd_log_addr(osd_log_addr), .osd_log_data(16'd0),
        .unmapped_cnt(16'd0), .exception_cnt(16'd0),
        .hsync(hsync), .vsync(vsync), .de(de), .r(r), .g(g), .b(b), .frame_cnt(frame_cnt)
    );

    integer fd, x, y;
    initial begin
        #100 reset = 0;
        // Рисуем прямоугольник меню (x=208..431, y=44..393) цветом 15 (белый) и шапку цветом 0 (чёрный)
        for (y = 0; y < 480; y = y + 1) begin
            for (x = 0; x < 640; x = x + 2) begin
                @(posedge clk);
                cpu_addr = 24'h120000 + y * 640 + x;
                if (x >= 208 && x < 432 && y >= 44 && y < 68) cpu_dout = 16'h0000;
                else if (x >= 208 && x < 432 && y >= 68 && y < 394) cpu_dout = 16'h0F0F;
                else cpu_dout = 16'h0707;
                cpu_write = 1; cpu_nUDS = 0; cpu_nLDS = 0;
            end
        end
        @(posedge clk);
        cpu_write = 0; cpu_nUDS = 1; cpu_nLDS = 1;

        // Ждём начала кадра и записываем 640x480 в PPM
        wait(vsync == 0); wait(vsync == 1);
        fd = $fopen("test_screen.ppm", "w");
        $fwrite(fd, "P3\n640 480\n255\n");
        for (y = 0; y < 525; y = y + 1) begin
            for (x = 0; x < 800; x = x + 1) begin
                @(posedge ce_pix);
                #1;
                if (de) $fwrite(fd, "%0d %0d %0d\n", r, g, b);
            end
        end
        $fclose(fd);
        $display("SIM_FRAME_SAVED_OK");
        $finish;
    end
endmodule
