module ddram_68 (
    input  wire        clk,
    input  wire        reset,

    // CPU 68000 interface (byte address in the 8 MB DDR window)
    input  wire        cpu_req,
    input  wire        cpu_wr,
    input  wire [22:0] cpu_addr,   // byte address 0..8MB-1
    input  wire [15:0] cpu_din,
    input  wire        cpu_uds,    // active high
    input  wire        cpu_lds,    // active high
    output reg  [15:0] cpu_dout,
    output reg         cpu_ready,
    output wire        cpu_idle,

    // Video line prefetch interface (640 bytes per scanline)
    input  wire        vid_line_start,
    input  wire [8:0]  vid_y,      // 0..479
    input  wire [9:0]  vid_x,      // 0..639
    output reg  [7:0]  vid_pix,

    // MiSTer DDRAM 64-bit interface (Base 0x20000000)
    output wire        DDRAM_CLK,
    input  wire        DDRAM_BUSY,
    output reg  [7:0]  DDRAM_BURSTCNT,
    output reg  [28:0] DDRAM_ADDR,
    input  wire [63:0] DDRAM_DOUT,
    input  wire        DDRAM_DOUT_READY,
    output reg         DDRAM_RD,
    output reg  [63:0] DDRAM_DIN,
    output reg  [7:0]  DDRAM_BE,
    output reg         DDRAM_WE
);
    assign DDRAM_CLK = clk;

    // 640-byte scanline buffer in M10K BRAM
    reg [7:0] line_buf [0:1023];
    localparam ST_CPU_WR_WAIT = 3'd4;
    always @(posedge clk) begin
        vid_pix <= line_buf[vid_x];
    end

    reg        line_pend;
    reg        prev_lstart;
    reg [6:0]  burst_idx;   // 0..79 (80 x 8 bytes = 640 bytes)
    reg [2:0] state;
    reg [15:0] ddr_wdog;
    localparam ST_IDLE      = 2'd0,
               ST_VID_READ  = 2'd1,
               ST_CPU_WAIT  = 2'd2,
               ST_CPU_WR    = 2'd3;

    assign cpu_idle = (state == ST_IDLE);

    // Base DDR3 address: 0x20000000 -> word64 addr 0x04000000.
    // The low 128 KB of this window are reserved for the boot ROM.
    wire [28:0] ddr_cpu_word = 29'h04000000 + {9'd0, cpu_addr[22:3]};
    // Framebuffer starts at 0x110000 (offset 0x10000 = 8192 qwords from 0x04000000)
    wire [28:0] ddr_vid_line = 29'h04002000 + ({20'd0, vid_y} * 29'd80);

    wire [1:0] word_sel = cpu_addr[2:1]; // which 16-bit word inside 64-bit qword

    always @(posedge clk) begin
        if (reset) begin
            state          <= ST_IDLE;
            line_pend      <= 1'b0;
            prev_lstart    <= 1'b0;
            DDRAM_RD       <= 1'b0;
            DDRAM_WE       <= 1'b0;
            DDRAM_BURSTCNT <= 8'd1;
            DDRAM_ADDR     <= 29'd0;
            DDRAM_DIN      <= 64'd0;
            DDRAM_BE       <= 8'hFF;
            cpu_ready      <= 1'b0;
            cpu_dout       <= 16'h0000;
            burst_idx      <= 7'd0;
        end else begin
            cpu_ready <= 1'b0;
            if (vid_line_start && !prev_lstart) line_pend <= 1'b1;
            prev_lstart <= vid_line_start;

            case (state)
                ST_IDLE: begin
                    ddr_wdog <= 16'd0;
                    DDRAM_RD <= 1'b0;
                    DDRAM_WE <= 1'b0;
                    if (line_pend && !DDRAM_BUSY) begin
                        line_pend      <= 1'b0;
                        burst_idx      <= 7'd0;
                        DDRAM_ADDR     <= ddr_vid_line;
                        DDRAM_BURSTCNT <= 8'd80;
                        DDRAM_RD       <= 1'b1;
                        state          <= ST_VID_READ;
                    end else if (cpu_req && !cpu_ready && !DDRAM_BUSY) begin
                        DDRAM_ADDR     <= ddr_cpu_word;
                        DDRAM_BURSTCNT <= 8'd1;
                        if (cpu_wr) begin
                            // Big-endian 68000 byte order mapped into 64-bit little-endian DDR3
                            DDRAM_DIN <= {4{cpu_din[7:0], cpu_din[15:8]}};
                            case (word_sel)
                                2'd0: DDRAM_BE <= {6'b000000, cpu_lds, cpu_uds};
                                2'd1: DDRAM_BE <= {4'b0000, cpu_lds, cpu_uds, 2'b00};
                                2'd2: DDRAM_BE <= {2'b00, cpu_lds, cpu_uds, 4'b0000};
                                2'd3: DDRAM_BE <= {cpu_lds, cpu_uds, 6'b000000};
                            endcase
                            DDRAM_WE  <= 1'b1;
                            state     <= ST_CPU_WR;
                        end else begin
                            DDRAM_BE <= 8'hFF;
                            DDRAM_RD <= 1'b1;
                            state    <= ST_CPU_WAIT;
                        end
                    end
                end

                ST_VID_READ: begin
                    if (!DDRAM_BUSY) DDRAM_RD <= 1'b0;
                    if (DDRAM_DOUT_READY) begin
                        line_buf[{burst_idx, 3'd0}] <= DDRAM_DOUT[7:0];
                        line_buf[{burst_idx, 3'd1}] <= DDRAM_DOUT[15:8];
                        line_buf[{burst_idx, 3'd2}] <= DDRAM_DOUT[23:16];
                        line_buf[{burst_idx, 3'd3}] <= DDRAM_DOUT[31:24];
                        line_buf[{burst_idx, 3'd4}] <= DDRAM_DOUT[39:32];
                        line_buf[{burst_idx, 3'd5}] <= DDRAM_DOUT[47:40];
                        line_buf[{burst_idx, 3'd6}] <= DDRAM_DOUT[55:48];
                        line_buf[{burst_idx, 3'd7}] <= DDRAM_DOUT[63:56];
                        if (burst_idx == 7'd79) begin
                            state <= ST_IDLE;
                        end else begin
                            burst_idx <= burst_idx + 7'd1;
                        end
                    end
                end

                ST_CPU_WAIT: begin
                    if (!DDRAM_BUSY) DDRAM_RD <= 1'b0;
                    ddr_wdog <= ddr_wdog + 16'd1;
                    if (ddr_wdog == 16'hFFFF) begin cpu_dout <= 16'h0000; cpu_ready <= 1'b1; state <= ST_IDLE; end
                    if (DDRAM_DOUT_READY) begin
                        case (word_sel)
                            2'd0: cpu_dout <= {DDRAM_DOUT[7:0],   DDRAM_DOUT[15:8]};
                            2'd1: cpu_dout <= {DDRAM_DOUT[23:16], DDRAM_DOUT[31:24]};
                            2'd2: cpu_dout <= {DDRAM_DOUT[39:32], DDRAM_DOUT[47:40]};
                            2'd3: cpu_dout <= {DDRAM_DOUT[55:48], DDRAM_DOUT[63:56]};
                        endcase
                        cpu_ready <= 1'b1;
                        state     <= ST_IDLE;
                    end
                end

                ST_CPU_WR_WAIT: begin
                    ddr_wdog <= ddr_wdog + 16'd1;
                    if (!DDRAM_BUSY || ddr_wdog == 16'hFFFF) begin
                        DDRAM_WE  <= 1'b0;
                        cpu_ready <= 1'b1;
                        state     <= ST_IDLE;
                    end
                end
                ST_CPU_WR: begin
                    ddr_wdog <= ddr_wdog + 16'd1;
                    if (DDRAM_BUSY) begin
                        state <= ST_CPU_WR_WAIT;
                    end else if (ddr_wdog == 16'hFFFF) begin
                        DDRAM_WE  <= 1'b0;
                        cpu_ready <= 1'b1;
                        state     <= ST_IDLE;
                    end
                end

                default: state <= ST_IDLE;
            endcase
        end
    end
endmodule
