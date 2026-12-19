module rom_68 (
    input  wire        clk,
    input  wire        wr_en,
    input  wire [15:0] wr_addr,
    input  wire [15:0] wr_data,
    input  wire [15:0] addr,
    output reg  [15:0] dout
);
    (* ramstyle = "M10K" *) reg [15:0] mem [0:65535];
    initial begin
        $readmemh("boot_rom.hex", mem);
    end
    always @(posedge clk) begin
        if (wr_en) mem[wr_addr] <= wr_data;
        dout <= mem[addr];
    end
endmodule
