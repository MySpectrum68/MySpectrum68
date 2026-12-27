`timescale 1ns / 1ps

// Self-checking testbench for console/rtl/oam_sprites.v
//
// It reproduces the real video timing (800x525, pixel enable = clk_sys / 2),
// programs OAM + pattern RAM, renders the expected frame in software and
// compares every pixel of every active line buffer entry.  It also checks
// that the sprite FSM never writes into the line-buffer bank that is being
// displayed at that moment.
//
// Run from console/tb:
//   iverilog -g2012 -Wall -o tb_oam.vvp tb_oam_sprites.v ../rtl/oam_sprites.v
//   vvp tb_oam.vvp

module tb_oam_sprites;

    // ------------------------------------------------------------------
    // Clocks / video timing
    // ------------------------------------------------------------------
    reg clk_sys = 1'b0;
    always #10 clk_sys = ~clk_sys;          // 50 MHz

    reg ce_pix = 1'b0;
    always @(posedge clk_sys) ce_pix <= ~ce_pix;   // same as top: 25 MHz pixel enable

    reg reset = 1'b1;
    reg [9:0] hcnt = 10'd0;
    reg [9:0] vcnt = 10'd0;
    integer frame = 0;

    always @(posedge clk_sys) begin
        if (reset) begin
            hcnt  <= 10'd0;
            vcnt  <= 10'd0;
            frame <= 0;
        end else if (ce_pix) begin
            if (hcnt == 10'd799) begin
                hcnt <= 10'd0;
                if (vcnt == 10'd524) begin
                    vcnt  <= 10'd0;
                    frame <= frame + 1;
                end else begin
                    vcnt <= vcnt + 10'd1;
                end
            end else begin
                hcnt <= hcnt + 10'd1;
            end
        end
    end

    // ------------------------------------------------------------------
    // DUT
    // ------------------------------------------------------------------
    reg         oam_we   = 1'b0;
    reg  [8:0]  oam_addr = 9'd0;
    reg  [15:0] oam_din  = 16'd0;
    reg  [1:0]  oam_be   = 2'b00;
    reg         pat_we   = 1'b0;
    reg  [12:0] pat_addr = 13'd0;
    reg  [15:0] pat_din  = 16'd0;
    reg  [1:0]  pat_be   = 2'b00;

    wire [3:0]  spr_pixel;
    wire        spr_active;
    wire        spr_prio;
    wire        cursor_en;

    oam_sprites dut (
        .clk_sys      (clk_sys),
        .clk_pix      (ce_pix),
        .reset        (reset),
        .oam_we       (oam_we),
        .oam_addr     (oam_addr),
        .oam_din      (oam_din),
        .oam_be       (oam_be),
        .pat_we       (pat_we),
        .pat_addr     (pat_addr),
        .pat_din      (pat_din),
        .pat_be       (pat_be),
        .ddr_pat_we   (1'b0),
        .ddr_pat_addr (14'd0),
        .ddr_pat_din  (16'd0),
        .ddr_pat_uds  (1'b0),
        .ddr_pat_lds  (1'b0),
        .mouse_x      (10'd0),
        .mouse_y      (9'd0),
        .cursor_en    (cursor_en),
        .hcnt         (hcnt),
        .vcnt         (vcnt),
        .spr_pixel    (spr_pixel),
        .spr_active   (spr_active),
        .spr_prio     (spr_prio)
    );

    // ------------------------------------------------------------------
    // Pattern model
    // ------------------------------------------------------------------
    function [3:0] pat_pixel;
        input [7:0] tile;
        input [3:0] row;
        input [3:0] col;
        integer v;
        begin
            case (tile)
                8'd1:    v = ((col + row * 3) % 15) + 1;
                8'd2:    v = ((col * 5 + row * 7) % 15) + 1;
                8'd3:    v = ((col == row) || (row == 4'd7)) ? 0
                                                             : (((col * 3 + row * 5) % 15) + 1);
                8'd4:    v = ((col + row * 11) % 15) + 1;
                default: v = 0;
            endcase
            pat_pixel = v[3:0];
        end
    endfunction

    // ------------------------------------------------------------------
    // OAM / pattern write tasks
    // ------------------------------------------------------------------
    task oam_write_word;
        input [8:0]  byte_off;   // byte offset inside 512-byte OAM window
        input [15:0] data;
        begin
            @(negedge clk_sys);
            oam_we   = 1'b1;
            oam_addr = byte_off;
            oam_din  = data;
            oam_be   = 2'b11;
            @(negedge clk_sys);
            oam_we   = 1'b0;
            oam_be   = 2'b00;
        end
    endtask

    task pat_write_word;
        input [11:0] word_idx;   // logical 16-bit word inside pattern RAM
        input [15:0] data;
        begin
            @(negedge clk_sys);
            pat_we   = 1'b1;
            pat_addr = {word_idx, 1'b0};
            pat_din  = data;
            pat_be   = 2'b11;
            @(negedge clk_sys);
            pat_we   = 1'b0;
            pat_be   = 2'b00;
        end
    endtask

    task program_patterns;
        integer tt, rr, ww;
        reg [7:0] tile;
        reg [3:0] row;
        reg [15:0] wd;
        reg [11:0] widx;
        begin
            for (tt = 1; tt <= 4; tt = tt + 1) begin
                tile = tt[7:0];
                for (rr = 0; rr < 16; rr = rr + 1) begin
                    row = rr[3:0];
                    for (ww = 0; ww < 4; ww = ww + 1) begin
                        wd = { pat_pixel(tile, row, ww * 4 + 0),
                               pat_pixel(tile, row, ww * 4 + 1),
                               pat_pixel(tile, row, ww * 4 + 2),
                               pat_pixel(tile, row, ww * 4 + 3) };
                        widx = tile * 64 + rr * 4 + ww;
                        pat_write_word(widx, wd);
                    end
                end
            end
        end
    endtask

    // Shadow OAM used by the reference renderer
    integer     s_x    [0:63];
    integer     s_y    [0:63];
    reg [7:0]   s_pat  [0:63];
    reg [7:0]   s_attr [0:63];
    reg         s_used [0:63];

    task put_sprite;
        input integer     slot;
        input integer     x;
        input integer     y;
        input [7:0]       tile;
        input [7:0]       attr;
        reg [15:0] tx, ty;
        begin
            s_x[slot]    = x;
            s_y[slot]    = y;
            s_pat[slot]  = tile;
            s_attr[slot] = attr;
            s_used[slot] = 1'b1;
            tx = x[15:0];
            ty = y[15:0];
            oam_write_word(slot * 8 + 0, tx);
            oam_write_word(slot * 8 + 2, ty);
            oam_write_word(slot * 8 + 4, {tile, attr});
        end
    endtask

    // ------------------------------------------------------------------
    // Reference line-buffer renderer
    // ------------------------------------------------------------------
    reg [3:0] exp_pix  [0:307199];
    reg       exp_prio [0:307199];

    task build_expected;
        integer idx, y, slot, k, nsel, h, dy, raw_row, row, px, step, effx, nib, scrx, width;
        integer sel [0:15];
        reg [7:0] tile, attr;
        begin
            for (idx = 0; idx < 307200; idx = idx + 1) begin
                exp_pix[idx]  = 4'd0;
                exp_prio[idx] = 1'b0;
            end

            for (y = 0; y < 480; y = y + 1) begin
                nsel = 0;
                // Scan ascending, first 16 eligible sprites, slot 63 is reserved.
                for (slot = 0; slot < 63; slot = slot + 1) begin
                    if (s_used[slot] && s_attr[slot][0]) begin
                        h  = s_attr[slot][1] ? 32 : 16;
                        dy = y - s_y[slot];
                        if (dy >= 0 && dy < h && nsel < 16) begin
                            sel[nsel] = slot;
                            nsel = nsel + 1;
                        end
                    end
                end

                // DUT renders from the last selected slot down to the first.
                for (k = nsel - 1; k >= 0; k = k - 1) begin
                    slot = sel[k];
                    attr = s_attr[slot];
                    tile = s_pat[slot];
                    h    = attr[1] ? 32 : 16;
                    dy   = y - s_y[slot];
                    raw_row = attr[1] ? (dy >> 1) : dy;
                    row     = attr[3] ? (15 - raw_row) : raw_row;
                    width   = attr[1] ? 32 : 16;
                    for (px = 0; px < width; px = px + 1) begin
                        step = attr[1] ? (px >> 1) : px;
                        effx = attr[2] ? (15 - step) : step;
                        nib  = pat_pixel(tile, row[3:0], effx[3:0]);
                        scrx = s_x[slot] + px;
                        if (nib != 0 && scrx >= 0 && scrx < 640) begin
                            exp_pix[y * 640 + scrx]  = nib[3:0];
                            exp_prio[y * 640 + scrx] = attr[4];
                        end
                    end
                end
            end
        end
    endtask

    // ------------------------------------------------------------------
    // Checks
    // ------------------------------------------------------------------
    reg checking = 1'b0;
    integer errors = 0;
    integer checks = 0;
    integer hazards = 0;
    integer mismatch_prints = 0;
    integer out_checks = 0;
    integer out_errors = 0;
    integer out_prints = 0;
    integer busy_run = 0;
    integer max_busy = 0;
    integer oidx;

    always @(posedge clk_sys) begin
        if (reset) begin
            busy_run = 0;
            max_busy = 0;
        end else if (dut.state != 2'd0) begin
            busy_run = busy_run + 1;
        end else begin
            if (busy_run > max_busy) max_busy = busy_run;
            busy_run = 0;
        end
    end

    task check_line;
        input integer ln;
        integer xx, idx;
        reg       bank;
        reg [9:0] xxv;
        reg [4:0] got, expv;
        begin
            bank = ln % 2;
            for (xx = 0; xx < 640; xx = xx + 1) begin
                idx  = ln * 640 + xx;
                xxv  = xx[9:0];
                got  = dut.line_buf[{bank, xxv}];
                expv = {exp_prio[idx], exp_pix[idx]};
                checks = checks + 1;
                if (got !== expv) begin
                    errors = errors + 1;
                    if (mismatch_prints < 24) begin
                        mismatch_prints = mismatch_prints + 1;
                        $display("  MISMATCH frame=%0d line=%0d x=%0d got=%b exp=%b",
                                 frame, ln, xx, got, expv);
                    end
                end
            end
        end
    endtask

    always @(posedge clk_sys) begin
        if (checking && !reset) begin
            // The FSM must never write the bank that the raster is displaying.
            if (dut.lb_we && (hcnt >= 10'd2) && (hcnt < 10'd642) && (vcnt < 10'd480) &&
                (dut.lb_waddr[10] == vcnt[0])) begin
                hazards = hazards + 1;
                if (hazards <= 8)
                    $display("  BANK HAZARD frame=%0d line=%0d hcnt=%0d addr=%h",
                             frame, vcnt, hcnt, dut.lb_waddr);
            end

            // Inspect the line-buffer bank at the beginning of every active line.
            if (ce_pix && (hcnt == 10'd4) && (vcnt < 10'd480)) begin
                check_line(vcnt);
            end
        end
    end

    // Output stream check.  At a clk_sys edge with clk_pix==1 the DUT latches
    // spr_* from line_buf[sx_rd], where sx_rd = hcnt-1 (and 0 at the end of
    // the active window).  Half a clk_sys cycle later (negedge, clk_pix==0,
    // hcnt already incremented) the pixel on the outputs corresponds to
    // x = hcnt-2, except the last sample of the line (hcnt==642) -> x=0.
    always @(negedge clk_sys) begin
        if (checking && !reset && (ce_pix == 1'b0) &&
            (hcnt >= 10'd3) && (hcnt <= 10'd642) && (vcnt < 10'd480)) begin
            oidx = vcnt * 640 + ((hcnt == 10'd642) ? 0 : (hcnt - 10'd2));
            out_checks = out_checks + 1;
            if ((spr_pixel !== exp_pix[oidx]) ||
                (spr_active !== (exp_pix[oidx] != 4'd0)) ||
                (spr_prio !== exp_prio[oidx])) begin
                out_errors = out_errors + 1;
                if (out_prints < 16) begin
                    out_prints = out_prints + 1;
                    $display("  OUTPUT MISMATCH frame=%0d line=%0d hcnt=%0d x=%0d got pix=%h act=%b prio=%b exp pix=%h prio=%b",
                             frame, vcnt, hcnt,
                             (hcnt == 10'd642) ? 0 : (hcnt - 10'd2),
                             spr_pixel, spr_active, spr_prio,
                             exp_pix[oidx], exp_prio[oidx]);
                end
            end
        end
    end

    // ------------------------------------------------------------------
    // Test stimulus
    // ------------------------------------------------------------------
    integer i;
    integer x, y;
    initial begin
        for (i = 0; i < 64; i = i + 1) begin
            s_x[i] = 0; s_y[i] = 0; s_pat[i] = 0; s_attr[i] = 0; s_used[i] = 0;
        end

        reset = 1'b1;
        repeat (8) @(posedge clk_sys);
        #1 reset = 1'b0;

        program_patterns();

        // Scattered 16x16 sprites, screen-edge clipping.
        put_sprite(0, 100, 100, 8'd1, 8'h01);
        put_sprite(3,  -5, 200, 8'd1, 8'h01);
        put_sprite(4, 630, 220, 8'd2, 8'h01);

        // Two overlapping sprites: slot 1 (priority=1, transparent pixels)
        // over slot 2 (32x32, flipX+flipY, priority=0).
        put_sprite(1, 300, 100, 8'd3, 8'h11);
        put_sprite(2, 296, 102, 8'd2, 8'h0F);

        // Lines 0/1/2 must be pre-rendered during vblank.
        put_sprite(5,  50, 0, 8'd1, 8'h01);
        put_sprite(6,  70, 1, 8'd2, 8'h03);
        put_sprite(7,  90, 2, 8'd3, 8'h01);

        // FlipX / flipY on plain 16x16 sprites.
        put_sprite(8,  50, 50, 8'd3, 8'h05);
        put_sprite(9,  80, 50, 8'd1, 8'h09);

        // Sprite on slot 63 must be ignored (reserved for the hardware cursor).
        put_sprite(63, 110, 50, 8'd1, 8'h01);

        // Worst case: 16 sprites of 32x32 on every line 340..371.
        for (i = 0; i < 16; i = i + 1) begin
            x = 10 + i * 40;
            y = 340;
            put_sprite(16 + i, x, y, 8'd2,
                       8'h03 | ((i % 2) ? 8'h04 : 8'h00) | ((i % 3) ? 8'h10 : 8'h00));
        end

        // 17th sprite in scan order on lines 344..359: must be dropped.
        put_sprite(32, 5, 344, 8'd1, 8'h01);

        build_expected();

        // Wait for the first vertical blank to pre-render lines 0/1, then
        // check the complete next frame.
        wait (frame == 1);
        checking = 1'b1;
        wait (frame == 2);
        checking = 1'b0;
        repeat (2) @(posedge clk_sys);

        $display("------------------------------------------------------------");
        $display("OAM sprite testbench: %0d checks, %0d mismatches, %0d bank hazards",
                 checks, errors, hazards);
        $display("Output stream: %0d checks, %0d mismatches", out_checks, out_errors);
        $display("Longest continuous sprite-FSM pass: %0d clk_sys cycles", max_busy);
        if (errors == 0 && hazards == 0 && out_errors == 0)
            $display("RESULT: PASS");
        else
            $display("RESULT: FAIL");
        $display("------------------------------------------------------------");
        $finish;
    end

endmodule
