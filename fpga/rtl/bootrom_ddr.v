`timescale 1ns / 1ps

// Load a 128 KB 68k boot ROM from the MiSTer OSD/SD stream into DDR.
//
// The stream is byte-wide (ioctl_wr/ioctl_dout).  A 68k ROM image is a
// sequence of big-endian 16-bit words, so the even byte is kept and the odd
// byte launches one 16-bit DDR write.  ioctl_wait deliberately pauses the
// host stream while that write is in flight; the boot ROM is not available
// from the old BRAM path any more.
//
// ioctl_index 0 is the automatically loaded boot.rom, index 1 is the manual
// F1 "Load boot.rom" entry.  Both are handled here.
module bootrom_ddr (
    input  wire        clk,
    input  wire        reset,          // active high, !pll_locked
    input  wire        ioctl_download,
    input  wire [15:0] ioctl_index,
    input  wire        ioctl_wr,
    input  wire [26:0] ioctl_addr,
    input  wire [7:0]  ioctl_dout,
    input  wire        mem_ready,      // one-cycle write completion from ddram_68

    output wire        ioctl_wait,
    output reg         rom_loaded,
    output reg         rom_from_sd,
    output wire        mem_req,
    output wire [22:0] mem_addr,
    output wire [15:0] mem_din
);
    reg        hi_valid;
    reg [7:0]  hi_byte;
    reg        pending;
    reg [22:0] wr_addr;
    reg [15:0] wr_data;
    reg        dl_active_d;
    reg        finish_pending;

    wire boot_index = (ioctl_index[5:0] == 6'd0) ||
                      (ioctl_index[5:0] == 6'd1);
    wire dl_active  = ioctl_download && boot_index;

    assign ioctl_wait = pending;
    assign mem_req    = pending;
    assign mem_addr   = wr_addr;
    assign mem_din    = wr_data;

    always @(posedge clk) begin
        if (reset) begin
            hi_valid       <= 1'b0;
            hi_byte        <= 8'd0;
            pending        <= 1'b0;
            wr_addr        <= 23'd0;
            wr_data        <= 16'd0;
            dl_active_d    <= 1'b0;
            finish_pending <= 1'b0;
            rom_loaded     <= 1'b0;
            rom_from_sd    <= 1'b0;
        end else begin
            dl_active_d <= dl_active;

            if (dl_active_d && !dl_active)
                finish_pending <= 1'b1;
            if (dl_active)
                finish_pending <= 1'b0;

            if (finish_pending && !pending && rom_from_sd) begin
                rom_loaded     <= 1'b1;
                finish_pending <= 1'b0;
            end

            if (pending) begin
                if (mem_ready)
                    pending <= 1'b0;
            end else if (dl_active && ioctl_wr) begin
                if (!ioctl_addr[0]) begin
                    hi_byte  <= ioctl_dout;
                    hi_valid <= 1'b1;
                end else if (hi_valid && (ioctl_addr[23:1] < 23'd65536)) begin
                    wr_addr     <= {5'd0, ioctl_addr[17:1], 1'b0};
                    wr_data     <= {hi_byte, ioctl_dout};
                    pending     <= 1'b1;
                    hi_valid    <= 1'b0;
                    rom_from_sd <= 1'b1;
                end
            end
        end
    end
endmodule
