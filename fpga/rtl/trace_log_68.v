module trace_log_68 (
    input  wire        clk,
    input  wire        reset,
    input  wire        cpu_valid,
    input  wire        cpu_write,
    input  wire [23:0] cpu_addr,
    input  wire [15:0] cpu_data,
    input  wire [3:0]  region_mask,

    input  wire [10:0] rd_word_addr,
    output reg  [15:0] rd_word_data,

    output reg  [10:0] log_count,
    output reg  [15:0] unmapped_cnt,
    output reg  [15:0] exception_cnt
);
    (* ramstyle = "M10K" *) reg [15:0] log_mem [0:2047];
    reg [31:0] cyc_cnt;
    reg [1:0]  wr_sub;
    reg [63:0] latched_entry;
    reg        writing;

    always @(posedge clk) begin
        rd_word_data <= log_mem[rd_word_addr];
    end

    always @(posedge clk) begin
        if (reset) begin
            cyc_cnt       <= 32'd0;
            log_count     <= 11'd0;
            unmapped_cnt  <= 16'd0;
            exception_cnt <= 16'd0;
            wr_sub        <= 2'd0;
            writing       <= 1'b0;
        end else begin
            cyc_cnt <= cyc_cnt + 32'd1;
            if (writing) begin
                case (wr_sub)
                    2'd0: log_mem[{log_count[8:0], 2'd0}] <= latched_entry[63:48];
                    2'd1: log_mem[{log_count[8:0], 2'd1}] <= latched_entry[47:32];
                    2'd2: log_mem[{log_count[8:0], 2'd2}] <= latched_entry[31:16];
                    2'd3: begin
                        log_mem[{log_count[8:0], 2'd3}] <= latched_entry[15:0];
                        log_count <= log_count + 11'd1;
                        writing   <= 1'b0;
                    end
                endcase
                wr_sub <= wr_sub + 2'd1;
            end else if (cpu_valid) begin
                if (region_mask == 4'b0000) unmapped_cnt <= unmapped_cnt + 16'd1;
                if (!cpu_write && (cpu_addr >= 24'h000008) && (cpu_addr < 24'h000040))
                    exception_cnt <= exception_cnt + 16'd1;

                // Записываем трассу после стартовой инициализации (cyc > 200000), где крутится основной цикл ОС!
                if (cyc_cnt > 32'd3500000 && log_count < 11'd512) begin
                    latched_entry <= {
                        cpu_write, 3'b000, region_mask, cpu_addr[23:16],
                        cpu_addr[15:0],
                        cpu_data[15:0],
                        cyc_cnt[15:0]
                    };
                    wr_sub  <= 2'd0;
                    writing <= 1'b1;
                end
            end
        end
    end
endmodule
