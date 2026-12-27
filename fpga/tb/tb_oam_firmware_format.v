`timescale 1ns / 1ps

// Regression test for the unified OAM pattern format.
//
// Firmware (rom/sprites.h, rom/kolobok.h, rom/mouse.h) now stores patterns at
// 0x1E0000 as packed 4bpp: two pixels per byte, high nibble = even X column,
// 128 bytes per 16x16 tile.  This testbench writes patterns in that format and
// checks whether hardware sprite 0 (pattern 1) renders the expected row.

module tb_oam_firmware_format;
    reg clk_sys = 1'b0;
    always #10 clk_sys = ~clk_sys;
    reg ce_pix = 1'b0;
    always @(posedge clk_sys) ce_pix <= ~ce_pix;

    reg reset = 1'b1;
    reg [9:0] hcnt = 0;
    reg [9:0] vcnt = 0;
    integer frame = 0;
    always @(posedge clk_sys) begin
        if (reset) begin
            hcnt <= 0; vcnt <= 0; frame <= 0;
        end else if (ce_pix) begin
            if (hcnt == 10'd799) begin
                hcnt <= 0;
                if (vcnt == 10'd524) begin vcnt <= 0; frame <= frame + 1; end
                else vcnt <= vcnt + 1;
            end else hcnt <= hcnt + 1;
        end
    end

    reg         oam_we = 0;
    reg  [8:0]  oam_addr = 0;
    reg  [15:0] oam_din = 0;
    reg  [1:0]  oam_be = 0;
    reg         ddr_pat_we = 0;
    reg  [13:0] ddr_pat_addr = 0;
    reg  [15:0] ddr_pat_din = 0;
    reg         ddr_uds = 0;
    reg         ddr_lds = 0;

    wire [3:0] spr_pixel;
    wire spr_active, spr_prio, cursor_en;

    oam_sprites dut (
        .clk_sys(clk_sys), .clk_pix(ce_pix), .reset(reset),
        .oam_we(oam_we), .oam_addr(oam_addr), .oam_din(oam_din), .oam_be(oam_be),
        .pat_we(1'b0), .pat_addr(13'd0), .pat_din(16'd0), .pat_be(2'b00),
        .ddr_pat_we(ddr_pat_we), .ddr_pat_addr(ddr_pat_addr),
        .ddr_pat_din(ddr_pat_din), .ddr_pat_uds(ddr_uds), .ddr_pat_lds(ddr_lds),
        .mouse_x(10'd0), .mouse_y(9'd0), .cursor_en(cursor_en),
        .hcnt(hcnt), .vcnt(vcnt),
        .spr_pixel(spr_pixel), .spr_active(spr_active), .spr_prio(spr_prio)
    );

    function [7:0] fw_pixel;
        input integer pat;
        input integer y;
        input integer x;
        begin
            if (pat == 1) fw_pixel = ((x + y * 3) % 15) + 1;
            else          fw_pixel = ((x * 2 + y) % 15) + 1;
        end
    endfunction

    // One 68000 byte store to the 0x1E0000 window as seen by oam_sprites.
    task ddr_byte_write;
        input [13:0] a;
        input [7:0]  val;
        begin
            @(negedge clk_sys);
            ddr_pat_we   = 1'b1;
            ddr_pat_addr = a;
            if (a[0] == 1'b0) begin
                ddr_pat_din = {val, 8'h00};   // UDS, high data byte
                ddr_uds = 1'b1; ddr_lds = 1'b0;
            end else begin
                ddr_pat_din = {8'h00, val};   // LDS, low data byte
                ddr_uds = 1'b0; ddr_lds = 1'b1;
            end
            @(negedge clk_sys);
            ddr_pat_we = 1'b0;
            ddr_uds = 1'b0;
            ddr_lds = 1'b0;
        end
    endtask

    task oam_word_write;
        input [8:0] off;
        input [15:0] data;
        begin
            @(negedge clk_sys);
            oam_we = 1'b1; oam_addr = off; oam_din = data; oam_be = 2'b11;
            @(negedge clk_sys);
            oam_we = 1'b0; oam_be = 2'b00;
        end
    endtask

    integer pat, yy, xx;
    integer mismatches = 0;
    reg [4:0] got;
    reg [3:0] exp;
    reg [7:0] fw;

    initial begin
        reset = 1'b1;
        repeat (8) @(posedge clk_sys);
        #1 reset = 1'b0;

        // Firmware fills pattern 0 and pattern 1 at 128 bytes per pattern.
        for (pat = 0; pat < 2; pat = pat + 1) begin
            for (yy = 0; yy < 16; yy = yy + 1) begin
                for (xx = 0; xx < 8; xx = xx + 1) begin
                    fw = (fw_pixel(pat, yy, xx * 2) << 4) |
                         fw_pixel(pat, yy, xx * 2 + 1);
                    ddr_byte_write(pat * 128 + yy * 8 + xx, fw);
                end
            end
        end

        // Sprite 0: screen (0,0), pattern 1, 16x16, enabled.
        oam_word_write(9'd0, 16'd0);
        oam_word_write(9'd2, 16'd0);
        oam_word_write(9'd4, {8'd1, 8'h01});

        // Line 0 is pre-rendered during vblank; check it in the next frame.
        wait (frame == 1);
        wait (hcnt == 10'd4 && vcnt == 10'd0);
        for (xx = 0; xx < 16; xx = xx + 1) begin
            got = dut.line_buf[{1'b0, xx[9:0]}];
            exp = fw_pixel(1, 0, xx);
            $display("  x=%0d got=%h expected_fw=%h", xx, got[3:0], exp);
            if (got[3:0] !== exp) mismatches = mismatches + 1;
        end

        $display("------------------------------------------------------------");
        $display("Firmware-format OAM pattern test: %0d/16 pixels wrong", mismatches);
        if (mismatches == 0)
            $display("RESULT: PASS");
        else
            $display("RESULT: BUG REPRODUCED");
        $display("------------------------------------------------------------");
        $finish;
    end
endmodule
