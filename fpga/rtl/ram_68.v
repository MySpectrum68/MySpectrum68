module ram_68 (
    input  wire        clk,
    input  wire [15:0] cpu_addr,
    input  wire [15:0] cpu_din,
    input  wire        cpu_we_hi,
    input  wire        cpu_we_lo,
    output reg  [15:0] cpu_dout,

    input  wire [16:0] vid_addr,
    output reg  [7:0]  vid_dout
);
    // 128KB (2^16 words) pure power-of-2 dual-port M10K RAM -> uses only 128 M10K blocks!
    reg [7:0] ram_hi [0:65535];
    reg [7:0] ram_lo [0:65535];

    always @(posedge clk) begin
        if (cpu_we_hi) ram_hi[cpu_addr] <= cpu_din[15:8];
        if (cpu_we_lo) ram_lo[cpu_addr] <= cpu_din[7:0];
        cpu_dout <= {ram_hi[cpu_addr], ram_lo[cpu_addr]};
    end

    reg [7:0] v_hi, v_lo;
    always @(posedge clk) begin
        v_hi <= ram_hi[vid_addr[16:1]];
        v_lo <= ram_lo[vid_addr[16:1]];
        vid_dout <= vid_addr[0] ? v_lo : v_hi;
    end
endmodule
