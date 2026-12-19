derive_pll_clocks
derive_clock_uncertainty

# core specific constraints

# TG68K runs at 25 MHz enable (ce_pix) inside 50 MHz clk_sys domain
set_multicycle_path -from [get_keepers {*u_cpu*}] -to [get_keepers {*u_cpu*}] -setup -end 2
set_multicycle_path -from [get_keepers {*u_cpu*}] -to [get_keepers {*u_cpu*}] -hold -end 1

# u_cpu_io multicycle (25 MHz enable inside 50 MHz clk_sys)
set_multicycle_path -from [get_keepers {*u_cpu*}] -setup -end 2
set_multicycle_path -from [get_keepers {*u_cpu*}] -hold -end 1
set_multicycle_path -to [get_keepers {*u_cpu*}] -setup -end 2
set_multicycle_path -to [get_keepers {*u_cpu*}] -hold -end 1
