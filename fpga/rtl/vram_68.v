module vram_plane_bank #(
    parameter DEPTH = 65536,
    parameter ADDR_W = 16
)(
    input  wire              clk,
    input  wire [ADDR_W-1:0] addr_a,
    input  wire [3:0]        din_a,
    input  wire              we_a,
    output reg  [3:0]        dout_a,
    input  wire [ADDR_W-1:0] addr_b,
    output reg  [3:0]        dout_b
);
    (* ramstyle = "M10K, no_rw_check" *) reg [3:0] mem [0:DEPTH-1];

    always @(posedge clk) begin
        if (we_a) mem[addr_a] <= din_a;
        dout_a <= mem[addr_a];
    end

    always @(posedge clk) begin
        dout_b <= mem[addr_b];
    end
endmodule

module vram_68 (
    input  wire        clk,
    input  wire [16:0] cpu_addr,   // 0..76799
    input  wire [15:0] cpu_din,    // [15:12]=x0, [11:8]=x1, [7:4]=x2, [3:0]=x3
    input  wire [3:0]  cpu_we_nib,
    output wire [15:0] cpu_dout,

    input  wire [18:0] vid_addr,   // 0..307199 (640x480)
    output reg  [7:0]  vid_dout
);
    wire cpu_hi = cpu_addr[16];
    wire vid_hi = vid_addr[18];

    wire [15:0] qa, qb, va, vb;
    reg         cpu_hi_d, vid_hi_d;
    reg  [1:0]  v_sub_d;

    vram_plane_bank #(.DEPTH(65536), .ADDR_W(16)) pa0 (.clk(clk), .addr_a(cpu_addr[15:0]), .din_a(cpu_din[15:12]), .we_a(!cpu_hi && cpu_we_nib[0]), .dout_a(qa[15:12]), .addr_b(vid_addr[17:2]), .dout_b(va[15:12]));
    vram_plane_bank #(.DEPTH(65536), .ADDR_W(16)) pa1 (.clk(clk), .addr_a(cpu_addr[15:0]), .din_a(cpu_din[11:8]),  .we_a(!cpu_hi && cpu_we_nib[1]), .dout_a(qa[11:8]),  .addr_b(vid_addr[17:2]), .dout_b(va[11:8]));
    vram_plane_bank #(.DEPTH(65536), .ADDR_W(16)) pa2 (.clk(clk), .addr_a(cpu_addr[15:0]), .din_a(cpu_din[7:4]),   .we_a(!cpu_hi && cpu_we_nib[2]), .dout_a(qa[7:4]),   .addr_b(vid_addr[17:2]), .dout_b(va[7:4]));
    vram_plane_bank #(.DEPTH(65536), .ADDR_W(16)) pa3 (.clk(clk), .addr_a(cpu_addr[15:0]), .din_a(cpu_din[3:0]),   .we_a(!cpu_hi && cpu_we_nib[3]), .dout_a(qa[3:0]),   .addr_b(vid_addr[17:2]), .dout_b(va[3:0]));

    vram_plane_bank #(.DEPTH(16384), .ADDR_W(14)) pb0 (.clk(clk), .addr_a(cpu_addr[13:0]), .din_a(cpu_din[15:12]), .we_a(cpu_hi && cpu_we_nib[0]), .dout_a(qb[15:12]), .addr_b(vid_addr[15:2]), .dout_b(vb[15:12]));
    vram_plane_bank #(.DEPTH(16384), .ADDR_W(14)) pb1 (.clk(clk), .addr_a(cpu_addr[13:0]), .din_a(cpu_din[11:8]),  .we_a(cpu_hi && cpu_we_nib[1]), .dout_a(qb[11:8]),  .addr_b(vid_addr[15:2]), .dout_b(vb[11:8]));
    vram_plane_bank #(.DEPTH(16384), .ADDR_W(14)) pb2 (.clk(clk), .addr_a(cpu_addr[13:0]), .din_a(cpu_din[7:4]),   .we_a(cpu_hi && cpu_we_nib[2]), .dout_a(qb[7:4]),   .addr_b(vid_addr[15:2]), .dout_b(vb[7:4]));
    vram_plane_bank #(.DEPTH(16384), .ADDR_W(14)) pb3 (.clk(clk), .addr_a(cpu_addr[13:0]), .din_a(cpu_din[3:0]),   .we_a(cpu_hi && cpu_we_nib[3]), .dout_a(qb[3:0]),   .addr_b(vid_addr[15:2]), .dout_b(vb[3:0]));

    always @(posedge clk) begin
        cpu_hi_d <= cpu_hi;
        vid_hi_d <= vid_hi;
        v_sub_d  <= vid_addr[1:0];
    end

    assign cpu_dout = cpu_hi_d ? qb : qa;
    wire [15:0] v_sel = vid_hi_d ? vb : va;

    always @(*) begin
        case (v_sub_d)
            2'd0: vid_dout = {4'd0, v_sel[15:12]};
            2'd1: vid_dout = {4'd0, v_sel[11:8]};
            2'd2: vid_dout = {4'd0, v_sel[7:4]};
            2'd3: vid_dout = {4'd0, v_sel[3:0]};
        endcase
    end
endmodule
