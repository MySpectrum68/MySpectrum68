`timescale 1ns / 1ps
module oam_sprites (
    input  wire        clk_sys,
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
    output reg         spr_active
);

    // OAM таблица атрибутов (256 x 16 бит = 512 Б -> 1 блок M10K / MLAB)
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

    // Pattern RAM: 4 банка по 4096 x 4 бит = ровно 8 блоков M10K (чистый шаблон Simple Dual-Port RAM)
    (* ramstyle = "M10K" *) reg [3:0] pat_b0 [0:4095];
    (* ramstyle = "M10K" *) reg [3:0] pat_b1 [0:4095];
    (* ramstyle = "M10K" *) reg [3:0] pat_b2 [0:4095];
    (* ramstyle = "M10K" *) reg [3:0] pat_b3 [0:4095];

    wire [11:0] pm_waddr = ddr_pat_we ? ddr_pat_addr[13:2] : pat_addr[12:1];
    wire [3:0]  pm_we_nib = ddr_pat_we ?
        (!ddr_pat_addr[1] ? {ddr_pat_uds, ddr_pat_lds, 2'b00} : {2'b00, ddr_pat_uds, ddr_pat_lds}) :
        {pat_be[1], pat_be[1], pat_be[0], pat_be[0]};
    wire [15:0] pm_wdata = ddr_pat_we ?
        {ddr_pat_din[11:8], ddr_pat_din[3:0], ddr_pat_din[11:8], ddr_pat_din[3:0]} :
        pat_din;

    wire [5:0]  cur_tile;
    wire [3:0]  cur_row;
    wire        cur_fx;
    wire        cur_2x;
    reg  [4:0]  render_slot;
    reg  [5:0]  render_px;
    wire [3:0]  src_x_step  = cur_2x ? render_px[4:1] : render_px[3:0];
    wire [3:0]  eff_px      = cur_fx ? (4'd15 - src_x_step) : src_x_step;
    wire [11:0] pat_rd_addr = {cur_tile, cur_row, eff_px[3:2]};
    reg  [15:0] pat_rd_data;

    always @(posedge clk_sys) begin
        if (pm_we_nib[3]) pat_b3[pm_waddr] <= pm_wdata[15:12];
        if (pm_we_nib[2]) pat_b2[pm_waddr] <= pm_wdata[11:8];
        if (pm_we_nib[1]) pat_b1[pm_waddr] <= pm_wdata[7:4];
        if (pm_we_nib[0]) pat_b0[pm_waddr] <= pm_wdata[3:0];
        pat_rd_data <= {pat_b3[pat_rd_addr], pat_b2[pat_rd_addr], pat_b1[pat_rd_addr], pat_b0[pat_rd_addr]};
    end

    // Строчный буфер на 1 блоке M10K (1024 x 4 бит)
    (* ramstyle = "M10K" *) reg [3:0] line_buf [0:2047];
    reg        lb_we;
    reg [10:0] lb_waddr;
    reg [3:0]  lb_wdata;
    wire [9:0] sx_rd    = (hcnt >= 10'd1 && hcnt < 10'd641) ? (hcnt - 10'd1) : 10'd0;
    wire [10:0] lb_raddr = {vcnt[0], sx_rd};
    reg  [3:0] lb_rdata;

    always @(posedge clk_sys) begin
        if (lb_we) line_buf[lb_waddr] <= lb_wdata;
        lb_rdata <= line_buf[lb_raddr];
    end

    reg signed [15:0] line_spr_x    [0:15];
    reg [3:0]         line_spr_row  [0:15];
    reg [5:0]         line_spr_tile [0:15];
    reg               line_spr_fx   [0:15];
    reg               line_spr_2x   [0:15];
    reg [4:0]         line_spr_cnt;

    reg [6:0]  scan_idx;
    reg [1:0]  state;

    reg [3:0]         nib;
    reg [3:0]         px_prev;
    reg [4:0]         px_step;
    reg signed [15:0] scr_x;

    localparam ST_IDLE   = 2'd0,
               ST_SCAN   = 2'd1,
               ST_RENDER = 2'd2;

    wire [9:0]         next_y    = (vcnt >= 10'd479) ? 10'd0 : (vcnt + 10'd1);
    wire signed [15:0] scan_y    = oam_mem[{scan_idx[5:0], 2'd1}];
    wire [15:0]        scan_w2   = oam_mem[{scan_idx[5:0], 2'd2}];
    wire [7:0]         scan_pat  = scan_w2[15:8];
    wire [7:0]         scan_attr = scan_w2[7:0];
    wire signed [15:0] dy_signed = $signed({6'd0, next_y}) - scan_y;
    wire signed [15:0] spr_h     = scan_attr[1] ? 16'sd32 : 16'sd16;
    wire [3:0]         raw_row   = scan_attr[1] ? dy_signed[4:1] : dy_signed[3:0];

    assign cur_tile = line_spr_tile[render_slot[3:0]];
    assign cur_row  = line_spr_row[render_slot[3:0]];
    assign cur_fx   = line_spr_fx[render_slot[3:0]];
    assign cur_2x   = line_spr_2x[render_slot[3:0]];
    wire [5:0] max_px = cur_2x ? 6'd32 : 6'd16;

    always @(posedge clk_sys) begin
        lb_we <= 1'b0;
        if (reset) begin
            state        <= ST_IDLE;
            scan_idx     <= 7'd0;
            line_spr_cnt <= 5'd0;
            spr_pixel    <= 4'd0;
            spr_active   <= 1'b0;
        end else begin
            case (state)
                ST_IDLE: begin
                    if (hcnt == 10'd642) begin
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
                            line_spr_tile[line_spr_cnt[3:0]] <= scan_pat[5:0];
                            line_spr_row[line_spr_cnt[3:0]]  <= scan_attr[3] ? (4'd15 - raw_row) : raw_row;
                            line_spr_fx[line_spr_cnt[3:0]]   <= scan_attr[2];
                            line_spr_2x[line_spr_cnt[3:0]]   <= scan_attr[1];
                            line_spr_cnt <= line_spr_cnt + 5'd1;
                        end
                        scan_idx <= scan_idx + 7'd1;
                    end else begin
                        render_slot <= 5'd0;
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
                            lb_waddr <= {next_y[0], scr_x[9:0]};
                            lb_wdata <= nib;
                        end
                    end
                    if (render_px < max_px) begin
                        render_px <= render_px + 6'd1;
                    end else begin
                        render_px <= 6'd0;
                        if (render_slot + 5'd1 < line_spr_cnt)
                            render_slot <= render_slot + 5'd1;
                        else
                            state <= ST_IDLE;
                    end
                end
                default: state <= ST_IDLE;
            endcase

            if (hcnt >= 10'd2 && hcnt < 10'd642 && vcnt < 10'd480) begin
                spr_pixel  <= lb_rdata;
                spr_active <= (lb_rdata != 4'd0);
                if (!lb_we) begin
                    lb_we    <= 1'b1;
                    lb_waddr <= {vcnt[0], hcnt - 10'd2};
                    lb_wdata <= 4'd0;
                end
            end else begin
                spr_pixel  <= 4'd0;
                spr_active <= 1'b0;
            end
        end
    end
endmodule
