`timescale 1ns/1ps
module tb_video_640;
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
    wire [16:0] vram_word_idx = vram_lin640[18:2];
    wire        vram_wr_en    = sel_vram && cpu_write && (!cpu_nUDS || !cpu_nLDS);
    wire [3:0]  vram_we_nib   = !vram_wr_en ? 4'b0000 :
                                (vram_lin640[1] == 1'b0) ? {!cpu_nUDS, !cpu_nLDS, 2'b00} :
                                                           {2'b00, !cpu_nUDS, !cpu_nLDS};
    wire [15:0] vram_din_nib  = {cpu_dout[11:8], cpu_dout[3:0], cpu_dout[11:8], cpu_dout[3:0]};

    wire [18:0] vid_addr;
    wire [7:0]  vid_dout;
    wire [15:0] vram_cpu_raw;

    vram_68 u_vram (
        .clk(clk), .cpu_addr(vram_word_idx), .cpu_din(vram_din_nib),
        .cpu_we_nib(vram_we_nib), .cpu_dout(vram_cpu_raw),
        .vid_addr(vid_addr), .vid_dout(vid_dout)
    );

    wire [8:0] osd_log_addr;
    wire hsync, vsync, de;
    wire [7:0] r, g, b;
    wire [31:0] frame_cnt;

    video_68 u_video (
        .clk_pix(ce_pix), .reset(reset), .border_col(8'd7),
        .pal_we(1'b0), .pal_addr(10'd0), .pal_din(8'd0),
        .vid_addr(vid_addr), .vid_dout(vid_dout), .dbg_leds(4'b1111), .show_log(1'b0),
        .osd_log_addr(osd_log_addr), .osd_log_data(16'd0),
        .unmapped_cnt(16'd0), .exception_cnt(16'd0),
        .hsync(hsync), .vsync(vsync), .de(de), .r(r), .g(g), .b(b), .frame_cnt(frame_cnt)
    );

    integer fd, x, y;
    initial begin
        #100 reset = 0;
        // Рисуем фон (7), чёрную рамку и окно меню 1-в-1 + однопиксельную сетку для проверки чёткости
        for (y = 0; y < 480; y = y + 1) begin
            for (x = 0; x < 640; x = x + 2) begin
                @(posedge clk);
                cpu_addr = 24'h120000 + y * 640 + x;
                if (x >= 208 && x < 432 && y >= 44 && y < 68) cpu_dout = 16'h0000;
                else if (x >= 208 && x < 432 && y >= 68 && y < 394) cpu_dout = (y[0] == 0 && x >= 220 && x < 260) ? 16'h000F : 16'h0F0F;
                else cpu_dout = 16'h0707;
                cpu_write = 1; cpu_nUDS = 0; cpu_nLDS = 0;
            end
        end
        @(posedge clk);
        cpu_write = 0; cpu_nUDS = 1; cpu_nLDS = 1;

        wait(vsync == 0); wait(vsync == 1);
        fd = $fopen("test_640.ppm", "w");
        $fwrite(fd, "P3\n640 480\n255\n");
        for (y = 0; y < 525; y = y + 1) begin
            for (x = 0; x < 800; x = x + 1) begin
                @(posedge ce_pix);
                #1;
                if (de) $fwrite(fd, "%0d %0d %0d\n", r, g, b);
            end
        end
        $fclose(fd);
        $display("SIM_640x480_CRISP_OK");
        $finish;
    end
endmodule
