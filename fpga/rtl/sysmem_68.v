module sysmem_68 (
    input  wire        clk,
    input  wire        cpu_we_hi,
    input  wire        cpu_we_lo,
    input  wire [16:0] cpu_addr,
    input  wire [15:0] cpu_din,
    output reg  [15:0] cpu_dout
);
    (* ramstyle = "M10K" *) reg [7:0] mem_hi [0:81919];
    (* ramstyle = "M10K" *) reg [7:0] mem_lo [0:81919];
    always @(posedge clk) begin
        if (cpu_we_hi) mem_hi[cpu_addr] <= cpu_din[15:8];
        if (cpu_we_lo) mem_lo[cpu_addr] <= cpu_din[7:0];
        cpu_dout <= {mem_hi[cpu_addr], mem_lo[cpu_addr]};
    end
endmodule
