#pragma once
#include <vector>
#include <cstdint>
#include <cmath>
#include <cstdio> 

using reg_t = uint64_t;

extern bool PERFECT_VALUE_PRED;
extern uint64_t VPQ_SIZE;
extern uint64_t ORACLECONF;
extern uint64_t INDEX_BITS;
extern uint64_t TAG_BITS;
extern uint64_t SVP_CONF_MAX;

class SVPentry {
public:
    reg_t tag;
    uint64_t confidence;
    uint64_t retired_value;
    int64_t stride;
    uint64_t instance_count;

    SVPentry(reg_t t = 0)
        : tag(t), confidence(0), retired_value(0), stride(0), instance_count(0) {}
};

class VPQentry {
public:
    reg_t PC;
    uint64_t value;
};

class value_prediction {
public:
    // Internal config params (newly added)
    uint64_t INDEX_BITS;
    uint64_t TAG_BITS;
    uint64_t CONF_MAX;
    uint64_t VPQ_SIZE;
    uint64_t SVP_SIZE;

    std::vector<VPQentry> VPQ;
    std::vector<SVPentry> SVP;

    uint64_t VPQ_head = 0;
    uint64_t VPQ_tail = 0;
    bool VPQ_head_phase = false;
    bool VPQ_tail_phase = false;

    unsigned int total_predictions = 0;
    unsigned int correct_predictions = 0;
    unsigned int incorrect_predictions = 0;

    unsigned int vpmeas_ineligible = 0;
    unsigned int vpmeas_eligible = 0; 
    unsigned int vpmeas_miss = 0; 
    unsigned int vpmeas_conf_corr = 0; 
    unsigned int vpmeas_conf_incorr = 0; 
    unsigned int vpmeas_unconf_corr = 0; 
    unsigned int vpmeas_unconf_incorr = 0;
    unsigned int inst_count = 0;

    // Constructor updated to take config params
    value_prediction(uint64_t index_bits, uint64_t tag_bits, uint64_t conf_max, uint64_t vpq_size);

    // bool predict(reg_t PC, int& pred_value);
    bool predict(reg_t PC, uint64_t &pred_value, bool &is_confident);
    bool confident(reg_t PC);
    int64_t get_prediction(reg_t PC);
    void allocate(reg_t PC);
    void squash_VPQ();
    void partial_squash(uint64_t VPQ_tail_checkpoint, bool VPQ_tail_phase_checkpoint);

    void update_oracle_stats(reg_t PC, int checker_val);
    void print_stats(FILE *fp);

    unsigned int stall_vpq(unsigned int bundle_eligible_vp);
    void debug_print_vp_state(FILE *fp, uint64_t retired_count);
};
