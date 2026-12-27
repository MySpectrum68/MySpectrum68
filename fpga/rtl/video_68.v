module video_68 (
    input  wire        clk_sys,
    input  wire        clk_pix,
    input  wire [9:0]  cursor_x,
    input  wire [8:0]  cursor_y,
    input  wire        cursor_en,
    input  wire [3:0]  spr_pixel,
    input  wire        spr_active,
    input  wire        spr_prio,
    output wire [9:0]  hcnt_out,
    output wire [9:0]  vcnt_out,
    input  wire        reset,
    input  wire [7:0]  border_col,
    input  wire [9:0]  scroll_x,
    input  wire [8:0]  scroll_y,
    input  wire        wide_scroll,
    input  wire [2:0]  text_mode,
    input  wire        txt_we,
    input  wire [11:0] txt_addr,
    input  wire [15:0] txt_din,
    input  wire [1:0]  txt_be,
    output reg  [15:0] txt_dout,
    input  wire        pal_we,
    input  wire [9:0]  pal_addr,
    input  wire [7:0]  pal_din,

    output wire [18:0] vid_addr,
    input  wire [7:0]  vid_dout,
    input  wire [3:0]  dbg_leds,
    input  wire        show_log,

    output wire [8:0]  osd_log_addr,
    input  wire [15:0] osd_log_data,
    input  wire [15:0] unmapped_cnt,
    input  wire [15:0] exception_cnt,

    output reg         hsync,
    output reg         vsync,
    output reg         de,
    output reg  [7:0]  r,
    output reg  [7:0]  g,
    output reg  [7:0]  b,
    output reg  [31:0] frame_cnt
);
    localparam H_ACTIVE = 10'd640, H_FP = 10'd16, H_SYNC = 10'd96, H_TOTAL = 10'd800;
    localparam V_ACTIVE = 10'd480, V_FP = 10'd10, V_SYNC = 10'd2,  V_TOTAL = 10'd525;

    reg [9:0] hcnt, vcnt;
    (* ramstyle = "M10K" *) reg [23:0] pal_ram [0:255];
    (* ramstyle = "M10K" *) reg [7:0] text_ram_hi [0:4095];
    (* ramstyle = "M10K" *) reg [7:0] text_ram_lo [0:4095];
    (* ramstyle = "M10K" *) reg [7:0] font16_rom  [0:4095];
    (* ramstyle = "M10K" *) reg [7:0] font8_rom   [0:2047];

    initial begin
        $readmemh("font16.hex", font16_rom);
        $readmemh("font8.hex",  font8_rom);
        pal_ram[0]=24'h000000;  pal_ram[1]=24'h0000CD;  pal_ram[2]=24'hCD0000;  pal_ram[3]=24'hCD00CD;
        pal_ram[4]=24'h00CD00;  pal_ram[5]=24'h00CDCD;  pal_ram[6]=24'hCDCD00;  pal_ram[7]=24'hCDCDCD;
        pal_ram[8]=24'h000000;  pal_ram[9]=24'h0000FF;  pal_ram[10]=24'hFF0000; pal_ram[11]=24'hFF00FF;
        pal_ram[12]=24'h00FF00; pal_ram[13]=24'h00FFFF; pal_ram[14]=24'hFFFF00; pal_ram[15]=24'hFFFFFF;
    end

    always @(posedge clk_sys) begin
        if (txt_we && txt_be[1]) text_ram_hi[txt_addr] <= txt_din[15:8];
        if (txt_we && txt_be[0]) text_ram_lo[txt_addr] <= txt_din[7:0];
        txt_dout <= {text_ram_hi[txt_addr], text_ram_lo[txt_addr]};
    end

    always @(posedge clk_sys) begin
        if (pal_we) begin
            case (pal_addr[1:0])
                2'd1: pal_ram[pal_addr[9:2]][23:16] <= pal_din;
                2'd2: pal_ram[pal_addr[9:2]][15:8] <= pal_din;
                2'd3: pal_ram[pal_addr[9:2]][7:0] <= pal_din;
                default: ;
            endcase
        end
    end

    always @(posedge clk_sys) if (clk_pix) begin
        if (reset) begin hcnt <= 10'd0; vcnt <= 10'd0; frame_cnt <= 32'd0; end
        else if (hcnt == H_TOTAL - 10'd1) begin
            hcnt <= 10'd0;
            if (vcnt == V_TOTAL - 10'd1) begin vcnt <= 10'd0; frame_cnt <= frame_cnt + 32'd1; end
            else vcnt <= vcnt + 10'd1;
        end else hcnt <= hcnt + 10'd1;
    end
    wire [8:0] sy_full = (vcnt < 10'd480) ? vcnt[8:0] : 9'd0;
    wire [9:0] sx_full = (hcnt >= 10'd2 && hcnt < 10'd642) ? (hcnt - 10'd2) : 10'd0;
    wire [10:0] sx_sum = {1'b0, sx_full} + {1'b0, scroll_x};
    wire [9:0]  sx_scr = wide_scroll ? sx_sum[9:0] : ((sx_sum >= 11'd640) ? (sx_sum - 11'd640) : sx_sum[9:0]);
    wire [9:0]  sy_sum = {1'b0, sy_full} + {1'b0, scroll_y};
    wire [8:0]  sy_scr = wide_scroll ? sy_sum[8:0] : ((sy_sum >= 10'd480) ? (sy_sum - 10'd480) : sy_sum[8:0]);
    wire [18:0] sy_mul_640 = {1'b0, sy_scr, 9'd0} + {3'd0, sy_scr, 7'd0};
    assign vid_addr = wide_scroll ? {sy_scr[8:0], sx_scr[9:0]} : (sy_mul_640 + {9'd0, sx_scr});

    wire [1:0] t_sz      = text_mode[1:0];
    wire       t_transp  = text_mode[2];
    wire [9:0] tx_pre    = (hcnt < 10'd640) ? hcnt : 10'd0;
    wire [6:0] t_col     = (t_sz == 2'd3) ? {1'b0, tx_pre[9:4]} : tx_pre[9:3];
    wire [5:0] t_row     = (t_sz == 2'd2) ? sy_full[8:3] : {1'b0, sy_full[8:4]};
    wire [6:0] t_stride  = (t_sz == 2'd3) ? 7'd40 : 7'd80;
    wire [11:0] t_vaddr  = ({7'd0, t_row} * {6'd0, t_stride}) + {6'd0, t_col};
    wire [2:0] t_px_cur  = (t_sz == 2'd3) ? tx_pre[3:1] : tx_pre[2:0];

    reg [15:0] txt_cell_q;
    reg [7:0]  txt_attr_d1;
    reg [2:0]  txt_px_d1, txt_px_d2;
    reg [7:0]  f16_byte_q, f8_byte_q;

    always @(posedge clk_sys) begin
        txt_cell_q <= {text_ram_hi[t_vaddr], text_ram_lo[t_vaddr]};
        f16_byte_q <= font16_rom[{txt_cell_q[7:0], sy_full[3:0]}];
        f8_byte_q  <= font8_rom[{txt_cell_q[7:0], (t_sz == 2'd3) ? sy_full[3:1] : sy_full[2:0]}];
    end
    always @(posedge clk_sys) if (clk_pix) begin
        txt_px_d1   <= t_px_cur;
        txt_attr_d1 <= txt_cell_q[15:8];
        txt_px_d2   <= txt_px_d1;
    end

    wire [7:0] cur_fbyte   = (t_sz == 2'd1) ? f16_byte_q : f8_byte_q;
    wire       txt_bit_on  = cur_fbyte[3'd7 - txt_px_d2];
    wire [3:0] txt_fg_col  = txt_attr_d1[3:0];
    wire [3:0] txt_bg_col  = txt_attr_d1[7:4];
    wire       txt_has_pix = (t_sz != 2'd0) && (hcnt >= 10'd2 && hcnt < 10'd642) && (vcnt < 10'd480) &&
                             (!t_transp || txt_bit_on || (txt_bg_col != 4'd0));
    wire [7:0] txt_out_idx = txt_bit_on ? {4'd0, txt_fg_col} : {4'd0, txt_bg_col};

    function [19:0] hex_glyph(input [3:0] d);
        case (d)
            4'h0: hex_glyph = 20'b1111_1001_1001_1001_1111; 4'h1: hex_glyph = 20'b0010_0110_0010_0010_0111;
            4'h2: hex_glyph = 20'b1111_0001_1111_1000_1111; 4'h3: hex_glyph = 20'b1111_0001_0111_0001_1111;
            4'h4: hex_glyph = 20'b1001_1001_1111_0001_0001; 4'h5: hex_glyph = 20'b1111_1000_1111_0001_1111;
            4'h6: hex_glyph = 20'b1111_1000_1111_1001_1111; 4'h7: hex_glyph = 20'b1111_0001_0010_0100_0100;
            4'h8: hex_glyph = 20'b1111_1001_1111_1001_1111; 4'h9: hex_glyph = 20'b1111_1001_1111_0001_1111;
            4'hA: hex_glyph = 20'b0110_1001_1111_1001_1001; 4'hB: hex_glyph = 20'b1110_1001_1110_1001_1110;
            4'hC: hex_glyph = 20'b1111_1000_1000_1000_1111; 4'hD: hex_glyph = 20'b1110_1001_1001_1001_1110;
            4'hE: hex_glyph = 20'b1111_1000_1110_1000_1111; 4'hF: hex_glyph = 20'b1111_1000_1110_1000_1000;
        endcase
    endfunction

    wire in_left_box  = (hcnt >= 10'd16)  && (hcnt < 10'd216) && (vcnt >= 10'd24) && (vcnt < 10'd456);
    wire in_right_box = (hcnt >= 10'd424) && (hcnt < 10'd624) && (vcnt >= 10'd24) && (vcnt < 10'd456);
    wire in_log_box   = show_log && (in_left_box || in_right_box);
    wire [8:0] lx = in_right_box ? (hcnt - 10'd424) : (hcnt - 10'd16);
    wire [8:0] ly = vcnt - 10'd24;
    wire [5:0] log_row  = ly / 9'd12;
    wire [3:0] row_py   = (ly % 9'd12) >> 1;
    wire [4:0] char_col = lx / 9'd10;
    wire [3:0] col_px   = (lx % 9'd10) >> 1;
    wire [1:0] word_idx = char_col[3:2];
    wire [6:0] entry_idx = in_right_box ? ({1'b0, log_row} + 7'd36) : {1'b0, log_row};

    assign osd_log_addr = {entry_idx, word_idx};
    wire [15:0] cur_word = (char_col >= 5'd16) ? ((entry_idx == 7'd0) ? unmapped_cnt : exception_cnt) : osd_log_data;
    reg [3:0] nib;
    always @(*) begin
        case (char_col[1:0])
            2'd0: nib = cur_word[15:12]; 2'd1: nib = cur_word[11:8];
            2'd2: nib = cur_word[7:4];   2'd3: nib = cur_word[3:0];
        endcase
    end
    wire [19:0] glyph = hex_glyph(nib);
    wire glyph_on = in_log_box && (row_py < 4'd5) && (col_px < 4'd4) &&
                    glyph[(4'd4 - row_py) * 5'd4 + (4'd3 - col_px)];

    reg [7:0] dbg_col;
    reg       in_dbg;
    always @(*) begin
        in_dbg = 1'b0; dbg_col = border_col;
        if (show_log && vcnt >= 10'd4 && vcnt < 10'd12) begin
            if (hcnt >= 10'd4 && hcnt < 10'd12) begin in_dbg = 1'b1; dbg_col = dbg_leds[0] ? 8'd12 : 8'd10; end
            else if (hcnt >= 10'd16 && hcnt < 10'd24) begin in_dbg = 1'b1; dbg_col = dbg_leds[1] ? 8'd13 : 8'd10; end
            else if (hcnt >= 10'd28 && hcnt < 10'd36) begin in_dbg = 1'b1; dbg_col = dbg_leds[2] ? 8'd14 : 8'd10; end
            else if (hcnt >= 10'd40 && hcnt < 10'd48) begin in_dbg = 1'b1; dbg_col = dbg_leds[3] ? 8'd15 : 8'd10; end
        end
    end

    wire bg_opaque = (vid_dout[3:0] != 4'd0);
    wire show_spr  = spr_active && (!spr_prio || !bg_opaque);
    wire [7:0] base_pix = show_spr ? {4'd0, spr_pixel} : vid_dout;
    wire [7:0] pix_idx  = in_dbg ? dbg_col : (txt_has_pix ? txt_out_idx : base_pix);

    wire [9:0] cur_dx = sx_full - cursor_x;
    wire [8:0] cur_dy = vcnt - cursor_y;
    wire in_cur_box = cursor_en && (hcnt >= cursor_x + 10'd2) && (cur_dx < 10'd12) && (vcnt >= cursor_y) && (cur_dy < 9'd16);
    reg [1:0] cur_px;
    always @(*) begin
        cur_px = 2'd0;
        if (in_cur_box) begin
            case (cur_dy[3:0])
                4'd0: cur_px = (cur_dx==0)?1:0; 4'd1: cur_px = (cur_dx<=1)?1:0;
                4'd2: cur_px = (cur_dx==0||cur_dx==2)?1:(cur_dx==1)?2:0; 4'd3: cur_px = (cur_dx==0||cur_dx==3)?1:(cur_dx<3)?2:0;
                4'd4: cur_px = (cur_dx==0||cur_dx==4)?1:(cur_dx<4)?2:0; 4'd5: cur_px = (cur_dx==0||cur_dx==5)?1:(cur_dx<5)?2:0;
                4'd6: cur_px = (cur_dx==0||cur_dx==6)?1:(cur_dx<6)?2:0; 4'd7: cur_px = (cur_dx==0||cur_dx==7)?1:(cur_dx<7)?2:0;
                4'd8: cur_px = (cur_dx==0||cur_dx==8)?1:(cur_dx<8)?2:0; 4'd9: cur_px = (cur_dx==0||cur_dx==9)?1:(cur_dx<9)?2:0;
                4'd10: cur_px = (cur_dx==0||(cur_dx>=6&&cur_dx<=10))?1:(cur_dx<6)?2:0;
                4'd11: cur_px = (cur_dx==0||cur_dx==4||cur_dx==7)?1:(cur_dx<4||(cur_dx>4&&cur_dx<7))?2:0;
                4'd12: cur_px = (cur_dx==0||cur_dx==3||cur_dx==5||cur_dx==8)?1:(cur_dx<3||(cur_dx>5&&cur_dx<8))?2:0;
                4'd13: cur_px = (cur_dx==0||cur_dx==2||cur_dx==5||cur_dx==8)?1:(cur_dx==1||(cur_dx>5&&cur_dx<8))?2:0;
                4'd14: cur_px = (cur_dx==0||cur_dx==1||cur_dx==6||cur_dx==9)?1:(cur_dx>6&&cur_dx<9)?2:0;
                4'd15: cur_px = (cur_dx==7||cur_dx==8)?1:0;
            endcase
        end
    end
    wire [7:0] final_idx = (cur_px == 2'd1) ? 8'd0 : (cur_px == 2'd2) ? 8'd15 : pix_idx;

    reg de_d1, hsync_d1, vsync_d1;
    always @(posedge clk_sys) if (clk_pix) begin
        hsync_d1 <= ~((hcnt >= H_ACTIVE + H_FP + 10'd2) && (hcnt < H_ACTIVE + H_FP + H_SYNC + 10'd2));
        vsync_d1 <= ~((vcnt >= V_ACTIVE + V_FP) && (vcnt < V_ACTIVE + V_FP + V_SYNC));
        hsync    <= hsync_d1;
        vsync    <= vsync_d1;
        de_d1    <= (hcnt >= 10'd2 && hcnt < H_ACTIVE + 10'd2) && (vcnt < V_ACTIVE);
        de       <= de_d1;
        if (de_d1) begin
            if (glyph_on && !in_dbg) begin r <= (char_col >= 5'd16) ? 8'hFF : 8'h00; g <= 8'h00; b <= 8'h00; end
            else begin r <= pal_ram[final_idx][23:16]; g <= pal_ram[final_idx][15:8]; b <= pal_ram[final_idx][7:0]; end
        end else begin r <= pal_ram[border_col][23:16]; g <= pal_ram[border_col][15:8]; b <= pal_ram[border_col][7:0]; end
    end
    assign hcnt_out = hcnt;
    assign vcnt_out = vcnt;
endmodule
