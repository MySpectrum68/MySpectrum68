module kbd_68 (
    input  wire        clk,
    input  wire        reset,
    input  wire [10:0] ps2_key,
    input wire [15:0] joy_in,
    input  wire        rd_pop,
    output wire [7:0]  key_out,
    output reg         ctrl_del_rst
);
    reg        prev_stb, shift_down, ctrl_down;
    reg [7:0]  fifo [0:15];
    reg [3:0]  wr_ptr, rd_ptr;
    assign key_out = (wr_ptr != rd_ptr) ? fifo[rd_ptr] : 8'h00;

    wire [7:0] sc = ps2_key[7:0];
    wire       ext = ps2_key[8];
    wire       pressed = ps2_key[9];
    wire       stb = ps2_key[10];

    function [7:0] decode_ps2;
        input [7:0] code; input is_ext; input sh;
        begin
            decode_ps2 = 8'h00;
            if (is_ext) begin
                case (code)
                    8'h75: decode_ps2 = 8'd17; // Up
                    8'h72: decode_ps2 = 8'd18; // Down
                    8'h6B: decode_ps2 = 8'd19; // Left
                    8'h74: decode_ps2 = 8'd20; // Right
                    8'h5A: decode_ps2 = 8'd13; // Numpad Enter
                    8'h71: decode_ps2 = 8'd127; // Delete (DEL)
                    default: decode_ps2 = 8'h00;
                endcase
            end else begin
                case (code)
                    8'h5A: decode_ps2 = 8'd13; 8'h66: decode_ps2 = 8'd8;
                    8'h76: decode_ps2 = 8'd27; 8'h0D: decode_ps2 = 8'd9;
                    8'h29: decode_ps2 = 8'd32;
                    8'h05: decode_ps2 = 8'd1; 8'h06: decode_ps2 = 8'd2;
                    8'h04: decode_ps2 = 8'd3; 8'h0C: decode_ps2 = 8'd4;
                    8'h03: decode_ps2 = 8'd21; 8'h0B: decode_ps2 = 8'd22;
                    8'h83: decode_ps2 = 8'd23; 8'h0A: decode_ps2 = 8'd24;
                    8'h01: decode_ps2 = 8'd25; 8'h09: decode_ps2 = 8'd26;
                    8'h45: decode_ps2 = sh ? ")" : "0"; 8'h16: decode_ps2 = sh ? "!" : "1";
                    8'h1E: decode_ps2 = sh ? "@" : "2"; 8'h26: decode_ps2 = sh ? "#" : "3";
                    8'h25: decode_ps2 = sh ? "$" : "4"; 8'h2E: decode_ps2 = sh ? "%" : "5";
                    8'h36: decode_ps2 = sh ? "^" : "6"; 8'h3D: decode_ps2 = sh ? "&" : "7";
                    8'h3E: decode_ps2 = sh ? "*" : "8"; 8'h46: decode_ps2 = sh ? "(" : "9";
                    8'h1C: decode_ps2 = sh ? "A" : "a"; 8'h32: decode_ps2 = sh ? "B" : "b";
                    8'h21: decode_ps2 = sh ? "C" : "c"; 8'h23: decode_ps2 = sh ? "D" : "d";
                    8'h24: decode_ps2 = sh ? "E" : "e"; 8'h2B: decode_ps2 = sh ? "F" : "f";
                    8'h34: decode_ps2 = sh ? "G" : "g"; 8'h33: decode_ps2 = sh ? "H" : "h";
                    8'h43: decode_ps2 = sh ? "I" : "i"; 8'h3B: decode_ps2 = sh ? "J" : "j";
                    8'h42: decode_ps2 = sh ? "K" : "k"; 8'h4B: decode_ps2 = sh ? "L" : "l";
                    8'h3A: decode_ps2 = sh ? "M" : "m"; 8'h31: decode_ps2 = sh ? "N" : "n";
                    8'h44: decode_ps2 = sh ? "O" : "o"; 8'h4D: decode_ps2 = sh ? "P" : "p";
                    8'h15: decode_ps2 = sh ? "Q" : "q"; 8'h2D: decode_ps2 = sh ? "R" : "r";
                    8'h1B: decode_ps2 = sh ? "S" : "s"; 8'h2C: decode_ps2 = sh ? "T" : "t";
                    8'h3C: decode_ps2 = sh ? "U" : "u"; 8'h2A: decode_ps2 = sh ? "V" : "v";
                    8'h1D: decode_ps2 = sh ? "W" : "w"; 8'h22: decode_ps2 = sh ? "X" : "x";
                    8'h35: decode_ps2 = sh ? "Y" : "y"; 8'h1A: decode_ps2 = sh ? "Z" : "z";
                    8'h4E: decode_ps2 = sh ? "_" : "-"; 8'h55: decode_ps2 = sh ? "+" : "=";
                    8'h54: decode_ps2 = sh ? "{" : "["; 8'h5B: decode_ps2 = sh ? "}" : "]";
                    8'h5D: decode_ps2 = sh ? "|" : 8'h5C; 8'h4C: decode_ps2 = sh ? ":" : ";";
                    8'h52: decode_ps2 = sh ? 8'h22 : "'"; 8'h41: decode_ps2 = sh ? "<" : ",";
                    8'h49: decode_ps2 = sh ? ">" : "."; 8'h4A: decode_ps2 = sh ? "?" : "/";
                    8'h0E: decode_ps2 = sh ? "~" : "`"; default: decode_ps2 = 8'h00;
                endcase
            end
        end
    endfunction

    wire [7:0] ascii = decode_ps2(sc, ext, shift_down);

    // Геймпад MiSTer: A, B или Start -> Enter (13); Select или X/Y -> Esc (27)
    wire [7:0] joy_code = joy_in[3] ? 8'd17 : // Up
                          joy_in[2] ? 8'd18 : // Down
                          joy_in[1] ? 8'd19 : // Left
                          joy_in[0] ? 8'd20 : // Right
                          (joy_in[4] || joy_in[5] || joy_in[12]) ? 8'd13 : // A / B / Start -> Enter
                          (joy_in[13] || joy_in[8] || joy_in[9]) ? 8'd27 : // Select / X / Y -> Esc
                          8'd0;

    reg [7:0]  prev_joy_code;
    reg [23:0] joy_rep_cnt;
    wire       joy_trig = (joy_code != 8'd0) && ((joy_code != prev_joy_code) || (joy_rep_cnt == 24'd8000000));

    always @(posedge clk) begin
        if (reset) begin
            prev_stb <= 1'b0; shift_down <= 1'b0; ctrl_down <= 1'b0; ctrl_del_rst <= 1'b0;
            wr_ptr <= 4'd0; rd_ptr <= 4'd0; prev_joy_code <= 8'd0; joy_rep_cnt <= 24'd0;
        end else begin
            ctrl_del_rst <= 1'b0;
            if (rd_pop && (wr_ptr != rd_ptr)) rd_ptr <= rd_ptr + 4'd1;

            if (joy_code == 8'd0 || joy_code != prev_joy_code) joy_rep_cnt <= 24'd0;
            else if (joy_rep_cnt >= 24'd8000000) joy_rep_cnt <= 24'd5000000;
            else joy_rep_cnt <= joy_rep_cnt + 24'd1;
            prev_joy_code <= joy_code;

            if (stb != prev_stb) begin
                prev_stb <= stb;
                if (!ext && (sc == 8'h12 || sc == 8'h59)) shift_down <= pressed;
                else if (sc == 8'h14) ctrl_down <= pressed;
                else if (pressed && ctrl_down && ((ext && sc == 8'h71) || (!ext && sc == 8'h66))) ctrl_del_rst <= 1'b1; // Ctrl + Del = Reset!
                else if (pressed && ascii != 8'h00 && ((wr_ptr + 4'd1) != rd_ptr)) begin
                    fifo[wr_ptr] <= ascii; wr_ptr <= wr_ptr + 4'd1;
                end
            end else if (joy_trig && ((wr_ptr + 4'd1) != rd_ptr)) begin
                fifo[wr_ptr] <= joy_code; wr_ptr <= wr_ptr + 4'd1;
            end
        end
    end
endmodule
