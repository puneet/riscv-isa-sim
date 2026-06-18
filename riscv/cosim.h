#include <string>
#include <vector>
#include <utility>
#include <riscv/decode.h>
#include <riscv/cfg.h>
#include <tuple>



#ifndef RISCV_COSIM_H_
#define RISCV_COSIM_H_

typedef uint64_t regX_t;	// guided by XLEN
typedef uint64_t regF_t;	// guided by FLEN
typedef uint64_t regV_t;	// guided by VLEN

typedef std::pair<reg_t, freg_t> reg_change_t;

struct mem_log_t {
  reg_t addr;
  uint64_t val;
  uint8_t size;
};


// Information about a dside transaction observed on the DUT memory interface
struct DSideAccessInfo {
  // set when the access is a store, in which case `data` is the store data from
  // the DUT. Otherwise `data` is the load data provided to the DUT.
  bool store;
  // `addr` is the address and must be 32-bit aligned. `data` and `be` are
  // aligned to the address. For example an 8-bit store of 0xff to 0x12 has
  // `data` as 0x00ff0000, `addr` as 0x10 and `be` as 0b0100.
  regX_t data;
  regX_t addr;
  uint32_t be;

  // set if an error response to the transaction is seen.
  bool error;

  // `misaligned_first` and `misaligned_second` are set when the transaction is
  // generated for a misaligned store or load instruction.  `misaligned_first`
  // is true when the transaction is for the lower half and `misaligned_second`
  // is true when the transaction is for the upper half, if it exists.
  //
  // For example an unaligned 32-bit load to 0x3 produces a transaction with
  // `addr` as 0x0 and `misaligned_first` set to true, then a transaction with
  // `addr` as 0x4 and `misaligned_second` set to true. An unaligned 16-bit load
  // to 0x01 only produces a transaction with `addr` as 0x0 and
  // `misaligned_first` set to true, there is no second half.
  bool misaligned_first;
  bool misaligned_second;
};

class core_t			// Interface for cosim processor
{
  // Core specific

  virtual void enable_cosim() = 0;
  virtual void disable_cosim() = 0;
  virtual bool get_cosim_enabled() const = 0;

  // Set the debug request.
  //
  // When set to true the core will enter debug mode at the next step
  virtual void set_debug_req(bool debug_req) = 0; // core_t

  // Set the value of mcycle.
  //
  // The co-simulation model doesn't alter the value of mcycle itself (other
  // than instructions that do a direct CSR write). mcycle should be set to the
  // correct value before any `step` call that may execute an instruction that
  // observes the value of mcycle.
  //
  // A full 64-bit value is provided setting both the mcycle and mcycleh CSRs.
  virtual void set_mcycle(uint64_t mcycle) = 0; // core_t

  // Set the value of a CSR. This is used when it is needed to have direct
  // communication between DUT and Spike (e.g. Performance counters).
  virtual void set_csr(const int csr_num, const regX_t new_val) = 0; // core_t

  // Additional interface functions -- not defined/used in Ibex
  virtual regX_t get_gpr(uint32_t gpr_id) = 0; // core_t
  virtual void set_gpr(uint32_t gpr_id, regX_t new_gpr_value) = 0; // core_t
  virtual const uint64_t* get_fpr(uint32_t fpr_id) = 0; // core_t
  virtual void set_fpr(uint32_t fpr_id, uint64_t* val) = 0; // core_t
  virtual regX_t get_PC() = 0; // core_t
  virtual regX_t get_last_PC() = 0; // core_t
  virtual void set_PC(regX_t new_pc_value) = 0; // core_t
  virtual regX_t get_inst(regX_t pc) = 0; // core_t
  virtual regX_t get_last_inst() = 0; // core_t
  virtual regX_t get_csr_alt(uint32_t csr_id) = 0; // core_t


  virtual size_t get_mem_load_count() = 0; // core_t
  virtual mem_log_t get_mem_load(size_t index) = 0; // core_t
    
  virtual size_t get_mem_store_count() = 0; // core_t
  virtual mem_log_t get_mem_store(size_t index) = 0; // core_t
    
  virtual regX_t load_paddr(regX_t addr) = 0; // core_t
  virtual regX_t store_paddr(regX_t addr) = 0; // core_t
  virtual regX_t insn_paddr(regX_t addr) = 0;  // core_t

  // Step the co-simulator, checking register write and PC of executed
  // instruction match the supplied values. `write_reg` gives the index of the
  // written register along with `write_reg_data` which provides the data. A
  // `write_reg` of 0 indicates no register write occurred.
  //
  // `sync_trap` is set to true when the instruction caused a synchronous trap.
  // In this case the instruction doesn't retire so no register write occurs (so
  // `write_reg` must be 0).
  //
  // Returns false if there are any errors; use `get_errors` to obtain details
  // virtual bool step(uint32_t write_reg, regX_t write_reg_data, regX_t pc,
  //                   bool sync_trap, bool suppress_reg_write) = 0;
  virtual bool single_step() = 0; // core_t

  virtual uint32_t get_flen_alt() = 0; // core_t
  virtual uint32_t get_vlen() = 0; // core_t
  virtual uint32_t get_elen() = 0; // core_t

  virtual int get_priv_mode() = 0; // core_t

  virtual size_t get_reg_change_count() = 0; // core_t
  virtual reg_change_t get_reg_change(size_t index) = 0; // core_t
  
  virtual void disable_csr(uint csr_id, bool disable=true) = 0; // core_t

};

class cosim_t
{
  // Add a memory to the co-simulator environment.
  //
  // Use `backdoor_write_mem`/`backdoor_read_mem` to access it from the
  // simulation environment.
  virtual void add_memory(regX_t base_addr, size_t size) = 0; // cosim_t

  // Write bytes to co-simulator memory.
  //
  // returns false if write fails (e.g. because no memory exists at the bytes
  // being written).
  virtual bool backdoor_write_mem(regX_t addr, size_t len,
                                  const uint8_t *data_in) = 0; // cosim_t

  // Read bytes from co-simulator memory.
  //
  // returns false if read fails (e.g. because no memory exists at the bytes
  // being read).
  virtual bool backdoor_read_mem(regX_t addr, size_t len,
                                 uint8_t *data_out) = 0; // cosim_t


  // When more than one of `set_mip`, `set_nmi` or `set_debug_req` is called
  // before `step` which one takes effect is chosen by the co-simulator. Which
  // should take priority is architecturally defined by the RISC-V
  // specification.

  virtual void set_rom() = 0;	// cosim_t

  // virtual const char* get_dts();
  virtual core_t* get_hart(size_t i) = 0;
  // virtual const cfg_t &get_cfg();
  
};

cosim_t* init_spike(const char* cmdl);

cosim_t* init_spike(int argc, char** argv);


#endif  // RISCV_COSIM_H_
