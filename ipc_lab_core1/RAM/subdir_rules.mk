################################################################################
# Automatically-generated file. Do not edit!
################################################################################

SHELL = cmd.exe

# Each subdirectory must supply rules for building sources it contributes
build-1832710210: ../empty_ipc_lab_lp_cpu1.syscfg
	@echo 'SysConfig - building file: "$<"'
	"C:/ti/ccs2050/ccs/utils/sysconfig_1.27.0/sysconfig_cli.bat" -s "C:/ti/C2000Ware_26_00_00_00/.metadata/sdk.json" --script "C:/Users/brady/workspace_ccstheia/ipc_lab_core2/empty_ipc_lab_lp_cpu2.syscfg" --script "C:/Users/brady/workspace_ccstheia/ipc_lab_core1/empty_ipc_lab_lp_cpu1.syscfg" -o "syscfg" --compiler ccs
	@echo 'Finished building: "$<"'
	@echo ' '

syscfg/board.c: build-1832710210 ../empty_ipc_lab_lp_cpu1.syscfg
syscfg/board.h: build-1832710210
syscfg/board.cmd.genlibs: build-1832710210
syscfg/board.opt: build-1832710210
syscfg/board.json: build-1832710210
syscfg/pinmux.csv: build-1832710210
syscfg/epwm.dot: build-1832710210
syscfg/adc.dot: build-1832710210
syscfg/device_cmd.cmd: build-1832710210
syscfg/device_cmd.c: build-1832710210
syscfg/device_cmd.h: build-1832710210
syscfg/device_cmd.opt: build-1832710210
syscfg/device_cmd.cmd.genlibs: build-1832710210
syscfg/c2000ware_libraries.cmd.genlibs: build-1832710210
syscfg/c2000ware_libraries.opt: build-1832710210
syscfg/c2000ware_libraries.c: build-1832710210
syscfg/c2000ware_libraries.h: build-1832710210
syscfg/clocktree.h: build-1832710210
syscfg: build-1832710210

syscfg/%.obj: ./syscfg/%.c $(GEN_OPTS) | $(GEN_FILES) $(GEN_MISC_FILES)
	@echo 'C2000 Compiler - building file: "$<"'
	"C:/ti/ccs2050/ccs/tools/compiler/ti-cgt-c2000_25.11.0.LTS/bin/cl2000" -v28 -ml -mt --cla_support=cla1 --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu2 -Ooff --include_path="C:/Users/brady/workspace_ccstheia/ipc_lab_core1" --include_path="C:/ti/C2000Ware_26_00_00_00" --include_path="C:/Users/brady/workspace_ccstheia/ipc_lab_core1/device" --include_path="C:/ti/C2000Ware_26_00_00_00/driverlib/f2837xd/driverlib" --include_path="C:/ti/ccs2050/ccs/tools/compiler/ti-cgt-c2000_25.11.0.LTS/include" --define=CPU1 --diag_suppress=10063 --diag_warning=225 --diag_wrap=off --display_error_number --abi=eabi --preproc_with_compile --preproc_dependency="syscfg/$(basename $(<F)).d_raw" --include_path="C:/Users/brady/workspace_ccstheia/ipc_lab_core1/RAM/syscfg" --obj_directory="syscfg" $(GEN_OPTS__FLAG) "$<"
	@echo 'Finished building: "$<"'
	@echo ' '

lab_main_cpu1.obj: ../lab_main_cpu1.c $(GEN_OPTS) | $(GEN_FILES) $(GEN_MISC_FILES)
	@echo 'C2000 Compiler - building file: "$<"'
	"C:/ti/ccs2050/ccs/tools/compiler/ti-cgt-c2000_25.11.0.LTS/bin/cl2000" -v28 -ml -mt --cla_support=cla1 --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu2 -O4 --opt_for_speed=0 --fp_mode=relaxed --fp_reassoc=on --include_path="C:/Users/brady/workspace_ccstheia/ipc_lab_core1" --include_path="C:/ti/C2000Ware_26_00_00_00" --include_path="C:/Users/brady/workspace_ccstheia/ipc_lab_core1/device" --include_path="C:/ti/C2000Ware_26_00_00_00/driverlib/f2837xd/driverlib" --include_path="C:/ti/ccs2050/ccs/tools/compiler/ti-cgt-c2000_25.11.0.LTS/include" --define=CPU1 --diag_suppress=10063 --diag_warning=225 --diag_wrap=off --display_error_number --abi=eabi --preproc_with_compile --preproc_dependency="$(basename $(<F)).d_raw" --include_path="C:/Users/brady/workspace_ccstheia/ipc_lab_core1/RAM/syscfg" $(GEN_OPTS__FLAG) "$<"
	@echo 'Finished building: "$<"'
	@echo ' '


