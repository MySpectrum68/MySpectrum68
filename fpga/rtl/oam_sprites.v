`timescale 1ns / 1ps
module oam_sprites (
    input  wire        clk_sys,
    input  wire        clk_pix,
    input  wire        reset,
    input  wire        oam_we,
    input  wire [8:0]  oam_addr,
    input  wire [15:0] oam_din,
    input  wire [1:0]  oam_be,
    input  wire        pat_we,
    input  wire [12:0] pat_addr,
    input  wire [15:0] pat_din,
    input  wire [1:0]  pat_be,
    input  wire        ddr_pat_we,
    input  wire [13:0] ddr_pat_addr,
    input  wire [15:0] ddr_pat_din,
    input  wire        ddr_pat_uds,
    input  wire        ddr_pat_lds,
    input  wire [9:0]  mouse_x,
    input  wire [8:0]  mouse_y,
    output reg         cursor_en,
    input  wire [9:0]  hcnt,
    input  wire [9:0]  vcnt,
    output reg  [3:0]  spr_pixel,
    output reg         spr_active,
    output reg         spr_prio
);

    (* ramstyle = "MLAB" *) reg [15:0] oam_mem [0:255];

    integer i;
    initial begin
        for (i = 0; i < 256; i = i + 1) oam_mem[i] = 16'h0000;
        cursor_en = 1'b0;
    end

    always @(posedge clk_sys) begin
        if (reset) begin
            cursor_en <= 1'b0;
        end else if (oam_we) begin
            if (oam_be[0]) oam_mem[oam_addr[8:1]][7:0]  <= oam_din[7:0];
            if (oam_be[1]) oam_mem[oam_addr[8:1]][15:8] <= oam_din[15:8];
            if (oam_addr[8:1] == 8'd255 && oam_be[1])
                cursor_en <= oam_din[8];
        end
    end

    (* ramstyle = "M10K" *) reg [3:0] pat_b0 [0:16383];
    (* ramstyle = "M10K" *) reg [3:0] pat_b1 [0:16383];
    (* ramstyle = "M10K" *) reg [3:0] pat_b2 [0:16383];
    (* ramstyle = "M10K" *) reg [3:0] pat_b3 [0:16383];

    wire [13:0] pm_waddr  = ddr_pat_we ? {1'b0, ddr_pat_addr[13:1]} : {2'b00, pat_addr[12:1]};
    wire [3:0]  pm_we_nib = ddr_pat_we ?
        {ddr_pat_uds, ddr_pat_uds, ddr_pat_lds, ddr_pat_lds} :
        {pat_be[1], pat_be[1], pat_be[0], pat_be[0]};
    wire [15:0] pm_wdata  = ddr_pat_we ? ddr_pat_din : pat_din;

    wire [7:0]  cur_tile;
    wire [3:0]  cur_row;
    wire        cur_fx;
    wire        cur_2x;
    wire        cur_prio;
    reg  [4:0]  render_slot;
    reg  [5:0]  render_px;
    wire [3:0]  src_x_step  = cur_2x ? render_px[4:1] : render_px[3:0];
    wire [3:0]  eff_px      = cur_fx ? (4'd15 - src_x_step) : src_x_step;
    wire [13:0] pat_rd_addr = {cur_tile, cur_row, eff_px[3:2]};
    reg  [15:0] pat_rd_data;

    always @(posedge clk_sys) begin
        if (pm_we_nib[3]) pat_b3[pm_waddr] <= pm_wdata[15:12];
        if (pm_we_nib[2]) pat_b2[pm_waddr] <= pm_wdata[11:8];
        if (pm_we_nib[1]) pat_b1[pm_waddr] <= pm_wdata[7:4];
        if (pm_we_nib[0]) pat_b0[pm_waddr] <= pm_wdata[3:0];
        pat_rd_data <= {pat_b3[pat_rd_addr], pat_b2[pat_rd_addr], pat_b1[pat_rd_addr], pat_b0[pat_rd_addr]};
    end

    (* ramstyle = "M10K" *) reg [4:0] line_buf [0:2047];
    reg        lb_we;
    reg [10:0] lb_waddr;
    reg [4:0]  lb_wdata;
    wire [9:0] sx_rd    = (hcnt >= 10'd1 && hcnt < 10'd641) ? (hcnt - 10'd1) : 10'd0;
    wire [10:0] lb_raddr = {vcnt[0], sx_rd};
    reg  [4:0] lb_rdata;

    always @(posedge clk_sys) begin
        if (lb_we) line_buf[lb_waddr] <= lb_wdata;
        lb_rdata <= line_buf[lb_raddr];
    end

    reg signed [15:0] line_spr_x    [0:15];
    reg [3:0]         line_spr_row  [0:15];
    reg [7:0]         line_spr_tile [0:15];
    reg               line_spr_fx   [0:15];
    reg               line_spr_2x   [0:15];
    reg               line_spr_prio [0:15];
    reg [4:0]         line_spr_cnt;

    reg [9:0]  clear_x;
    reg [6:0]  scan_idx;
    reg [1:0]  state;
    reg [8:0]  render_y;      // target line, latched for the whole FSM pass
    reg        preload_done;  // lines 0/1 have been rendered at least once

    reg [3:0]         nib;
    reg [3:0]         px_prev;
    reg [4:0]         px_step;
    reg signed [15:0] scr_x;

    localparam ST_IDLE   = 2'd0,
               ST_CLEAR  = 2'd1,
               ST_SCAN   = 2'd2,
               ST_RENDER = 2'd3;

    // Two-line-ahead rendering.
    // While line N is on screen, render line N+2 into the same bank parity as
    // line N.  Line N+1 uses the opposite bank, so the pass is free to run
    // across the horizontal blank and the whole next line.  From hcnt==642
    // to the start of active video on line N+2 there are
    // (800-642) + 800 + 2 = 960 pixel clocks (1920 clk_sys cycles); the next
    // pass starts 800 pixel clocks (1600 clk_sys cycles) later.  The worst-case
    // pass (16 sprites of 32x32) is 1233 cycles, so it always finishes in time.
    // The target line is latched in render_y so that the bank does not change
    // in the middle of a pass when vcnt wraps.
    wire [9:0]  vcnt_p2     = {1'b0, vcnt[8:0]} + 10'd2;
    wire        render_trig = (hcnt == 10'd642) &&
                              ((vcnt < 10'd478) || (vcnt == 10'd480) || (vcnt == 10'd481));
    // Lines 0 and 1 are pre-rendered during vblank, ready for the next frame.
    wire [8:0]  render_y_n  = (vcnt == 10'd480) ? 9'd0 :
                              (vcnt == 10'd481) ? 9'd1 : vcnt_p2[8:0];
    wire signed [15:0] scan_y    = oam_mem[{scan_idx[5:0], 2'd1}];
    wire [15:0]        scan_w2   = oam_mem[{scan_idx[5:0], 2'd2}];
    wire [7:0]         scan_pat  = scan_w2[15:8];
    wire [7:0]         scan_attr = scan_w2[7:0];
    wire signed [15:0] dy_signed = $signed({7'd0, render_y}) - scan_y;
    wire signed [15:0] spr_h     = scan_attr[1] ? 16'sd32 : 16'sd16;
    wire [3:0]         raw_row   = scan_attr[1] ? dy_signed[4:1] : dy_signed[3:0];

    assign cur_tile = line_spr_tile[render_slot[3:0]];
    assign cur_row  = line_spr_row[render_slot[3:0]];
    assign cur_fx   = line_spr_fx[render_slot[3:0]];
    assign cur_2x   = line_spr_2x[render_slot[3:0]];
    assign cur_prio = line_spr_prio[render_slot[3:0]];
    wire [5:0] max_px = cur_2x ? 6'd32 : 6'd16;

    always @(posedge clk_sys) begin
        lb_we <= 1'b0;
        if (reset) begin
            state        <= ST_IDLE;
            clear_x      <= 10'd0;
            scan_idx     <= 7'd0;
            line_spr_cnt <= 5'd0;
            render_y     <= 9'd0;
            preload_done <= 1'b0;
            spr_pixel    <= 4'd0;
            spr_active   <= 1'b0;
            spr_prio     <= 1'b0;
        end else begin
            case (state)
                ST_IDLE: begin
                    if (render_trig) begin
                        render_y <= render_y_n;
                        clear_x  <= 10'd0;
                        state    <= ST_CLEAR;
                        if (vcnt == 10'd481) preload_done <= 1'b1;
                    end
                end
                ST_CLEAR: begin
                    lb_we    <= 1'b1;
                    lb_waddr <= {render_y[0], clear_x};
                    lb_wdata <= 5'd0;
                    if (clear_x < 10'd639) begin
                        clear_x <= clear_x + 10'd1;
                    end else begin
                        scan_idx     <= 7'd0;
                        line_spr_cnt <= 5'd0;
                        state        <= ST_SCAN;
                    end
                end
                ST_SCAN: begin
                    if (scan_idx < 7'd64) begin
                        if (scan_attr[0] && (scan_idx[5:0] != 6'd63) &&
                            (dy_signed >= 16'sd0) && (dy_signed < spr_h) && (line_spr_cnt < 5'd16)) begin
                            line_spr_x[line_spr_cnt[3:0]]    <= oam_mem[{scan_idx[5:0], 2'd0}];
                            line_spr_tile[line_spr_cnt[3:0]] <= scan_pat;
                            line_spr_row[line_spr_cnt[3:0]]  <= scan_attr[3] ? (4'd15 - raw_row) : raw_row;
                            line_spr_fx[line_spr_cnt[3:0]]   <= scan_attr[2];
                            line_spr_2x[line_spr_cnt[3:0]]   <= scan_attr[1];
                            line_spr_prio[line_spr_cnt[3:0]] <= scan_attr[4];
                            line_spr_cnt <= line_spr_cnt + 5'd1;
                        end
                        scan_idx <= scan_idx + 7'd1;
                    end else begin
                        render_slot <= (line_spr_cnt == 5'd0) ? 5'd0 : (line_spr_cnt - 5'd1);
                        render_px   <= 6'd0;
                        state       <= (line_spr_cnt == 5'd0) ? ST_IDLE : ST_RENDER;
                    end
                end
                ST_RENDER: begin
                    if (render_px > 6'd0 && render_px <= max_px) begin
                        px_step = cur_2x ? ((render_px - 6'd1) >> 1) : (render_px[4:0] - 5'd1);
                        px_prev = cur_fx ? (4'd15 - px_step[3:0]) : px_step[3:0];
                        case (px_prev[1:0])
                            2'd0: nib = pat_rd_data[15:12];
                            2'd1: nib = pat_rd_data[11:8];
                            2'd2: nib = pat_rd_data[7:4];
                            2'd3: nib = pat_rd_data[3:0];
                        endcase
                        scr_x = line_spr_x[render_slot[3:0]] + $signed({10'd0, render_px - 6'd1});
                        if (nib != 4'd0 && scr_x >= 16'sd0 && scr_x < 16'sd640) begin
                            lb_we    <= 1'b1;
                            lb_waddr <= {render_y[0], scr_x[9:0]};
                            lb_wdata <= {cur_prio, nib};
                        end
                    end
                    if (render_px < max_px) begin
                        render_px <= render_px + 6'd1;
                    end else begin
                        render_px <= 6'd0;
                        if (render_slot > 5'd0)
                            render_slot <= render_slot - 5'd1;
                        else
                            state <= ST_IDLE;
                    end
                end
                default: state <= ST_IDLE;
            endcase

            if (clk_pix) begin
                if (hcnt >= 10'd2 && hcnt < 10'd642 && vcnt < 10'd480 &&
                    (preload_done || vcnt >= 10'd2)) begin
                    spr_pixel  <= lb_rdata[3:0];
                    spr_active <= (lb_rdata[3:0] != 4'd0);
                    spr_prio   <= lb_rdata[4];
                end else begin
                    spr_pixel  <= 4'd0;
                    spr_active <= 1'b0;
                    spr_prio   <= 1'b0;
                end
            end
        end
    end
endmodule
