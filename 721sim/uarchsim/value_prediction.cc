#include "value_prediction.h"
#include "decode.h"
#include "parameters.h"
#include <cstdio>

value_prediction::value_prediction(uint64_t index_bits, uint64_t tag_bits, uint64_t conf_max, uint64_t vpq_size)
    : INDEX_BITS(index_bits),
      TAG_BITS(tag_bits),
      CONF_MAX(conf_max),
      VPQ_SIZE(vpq_size),
      SVP_SIZE(1 << INDEX_BITS) {
    
    SVP.resize(SVP_SIZE);
    VPQ.resize(VPQ_SIZE);
}

bool value_prediction::predict(reg_t PC, uint64_t &pred_value, bool &is_confident) {
    reg_t shifted_pc = PC >> 2;
    size_t idx = shifted_pc & ((1ULL << INDEX_BITS) - 1);
    reg_t pc_tag = (shifted_pc >> INDEX_BITS) & ((1ULL << TAG_BITS) - 1);

    bool is_predicted;
    if (SVP[idx].tag == pc_tag) {
        SVP[idx].instance_count++;
        pred_value = SVP[idx].retired_value + SVP[idx].instance_count * SVP[idx].stride;
        is_predicted = true;
        is_confident = (SVP[idx].confidence == CONF_MAX);
    }
    else {
        pred_value = 0;
        is_predicted = false;
        is_confident = false;
    }
    VPQ[VPQ_tail].PC = (pc_tag << INDEX_BITS) | idx;
    VPQ[VPQ_tail].value = pred_value;
    return is_predicted;
}

void value_prediction::squash_VPQ() {
    for (auto &entry : SVP) {
        entry.instance_count = 0;
    }
    VPQ_tail = VPQ_head;
    VPQ_tail_phase = VPQ_head_phase;
}

void value_prediction::partial_squash(uint64_t VPQ_tail_checkpoint, bool VPQ_tail_phase_checkpoint) {
    uint64_t i = VPQ_tail_checkpoint;
    bool phase = VPQ_tail_phase_checkpoint;
    while (i != VPQ_tail || phase != VPQ_tail_phase) {
        // Extract index and tag from stored PC
        size_t idx = VPQ[i].PC & ((1ULL << INDEX_BITS) - 1);
        reg_t pc_tag = (TAG_BITS > 0) ? (VPQ[i].PC >> INDEX_BITS) & ((1ULL << TAG_BITS) - 1) : 0;

        if (SVP[idx].tag == pc_tag) {
            SVP[idx].instance_count--;
        }
        // Advance circularly
        i = (i + 1) % VPQ_SIZE;
        if (i == 0) phase = !phase;
    }
}


unsigned int value_prediction::stall_vpq(unsigned int bundle_eligible_vp) {
    uint64_t free_entries;
    if (VPQ_head == VPQ_tail) {
        free_entries = (VPQ_head_phase == VPQ_tail_phase) ? VPQ_SIZE : 0;
    }
     else if (VPQ_tail > VPQ_head) {
        free_entries =  VPQ_SIZE - (VPQ_tail - VPQ_head);
    }
    else{
        free_entries = VPQ_head - VPQ_tail;
    }
    if(free_entries < bundle_eligible_vp)
        printf("vpq full\n");
    return bundle_eligible_vp > free_entries;
}

void value_prediction::update_oracle_stats(reg_t PC, int checker_val) {
    reg_t shifted_pc = PC >> 2;
    size_t idx = shifted_pc & ((1ULL << INDEX_BITS) - 1);
    
    // Only extract tag if TAG_BITS > 0
    reg_t pc_tag = 0;
    if (TAG_BITS > 0) {
        pc_tag = (shifted_pc >> INDEX_BITS) & ((1ULL << TAG_BITS) - 1);
    }

    if (SVP[idx].tag != pc_tag)
        return;

    int64_t predicted = SVP[idx].retired_value + SVP[idx].instance_count * SVP[idx].stride;
    total_predictions++;
    if (predicted == checker_val)
        correct_predictions++;
    else
        incorrect_predictions++;
}

void value_prediction::print_stats(FILE *fp) {
    fprintf(fp, "\n=== VALUE PREDICTOR ============================================================\n\n");

    fprintf(fp, "VP-eligible configuration:\n");
    fprintf(fp, "   predINTALU = %d\n", predINTALU);
    fprintf(fp, "   predFPALU  = %d\n", predFPALU);
    fprintf(fp, "   predLOAD   = %d\n", predLOAD);
    
    if (PERFECT_VALUE_PRED) {
        fprintf(fp, "\nVALUE PREDICTOR = perfect\n");
    }
    else {
        fprintf(fp, "\nVALUE PREDICTOR = stride (Project 4 spec. implementation)\n");
        fprintf(fp, "   VPQsize         = %lu\n", VPQ_SIZE);
        fprintf(fp, "   oracleconf      = %lu (oracle confidence)\n", ORACLECONF);
        fprintf(fp, "   # index bits    = %lu\n", INDEX_BITS);
        fprintf(fp, "   # tag bits      = %lu\n", TAG_BITS);
        fprintf(fp, "   confmax         = %lu\n", SVP_CONF_MAX);
    }

    uint64_t tag_bits = TAG_BITS;
    uint64_t conf_bits = (uint64_t)ceil(log2((double)(SVP_CONF_MAX + 1)));
    uint64_t instctr_bits = (uint64_t)ceil(log2((double)VPQ_SIZE));

    uint64_t total_bits_per_entry = tag_bits + conf_bits + 64 + 64 + instctr_bits;
    uint64_t total_storage_bits = (1ULL << INDEX_BITS) * total_bits_per_entry;
    double total_storage_bytes = total_storage_bits / 8.0;

    fprintf(fp, "\nCOST ACCOUNTING\n");
    if (PERFECT_VALUE_PRED) {
        fprintf(fp, "   Impossible.\n");
    }
    else {
        fprintf(fp, "   One SVP entry:\n");
        fprintf(fp, "      tag           : %3lu bits  // num_tag_bits\n", tag_bits);
        fprintf(fp, "      conf          : %3lu bits  // formula: ceil(log2(confmax+1))\n", conf_bits);
        fprintf(fp, "      retired_value :  64 bits  // RISCV64 integer size.\n");
        fprintf(fp, "      stride        :  64 bits  // RISCV64 integer size.\n");
        fprintf(fp, "      instance ctr  : %3lu bits  // ceil(log2(VPQsize))\n", instctr_bits);
        fprintf(fp, "      -------------------------\n");
        fprintf(fp, "      bits/SVP entry: %lu bits\n", total_bits_per_entry);
        fprintf(fp, "   Total storage cost (bits) = (%llu SVP entries x %lu bits/SVP entry) = %lu bits\n",
                (1ULL << INDEX_BITS), total_bits_per_entry, total_storage_bits);
        fprintf(fp, "   Total storage cost (bytes) = %.2f B (%.2f KB)\n",
                total_storage_bytes, total_storage_bytes / 1024.0);
    }
}


void value_prediction::debug_print_vp_state(FILE *fp, uint64_t retired_count) {
    fprintf(fp, "-------- DEBUG: retired instruction count = %" PRIu64 "\n", retired_count);
    fprintf(fp, "SVP entry #:   tag(hex)   conf   retired_value   stride   instance\n");
    for (size_t i = 0; i < SVP_SIZE; ++i) {
        fprintf(fp,"%10lu: %10" PRIx64 " %6d %15lu %8ld %10lu\n",
            i,
            SVP[i].tag,
            SVP[i].confidence,
            SVP[i].retired_value,
            SVP[i].stride,
            SVP[i].instance_count);
    }

    fprintf(fp, "VPQ entry #:   PC(hex)   PCtag(hex)   PCindex(hex)\n");
    uint64_t i = VPQ_head;
    bool phase = VPQ_head_phase;
    while (i != VPQ_tail || phase != VPQ_tail_phase) {
        reg_t PC = VPQ[i].PC;
        reg_t shifted_pc = PC >> 2;
        reg_t pc_index = shifted_pc & ((1ULL << INDEX_BITS) - 1);
        reg_t pc_tag = (TAG_BITS > 0) ? (shifted_pc >> INDEX_BITS) & ((1ULL << TAG_BITS) - 1) : 0;

        fprintf(fp, "%12lu: %10" PRIx64 " %12" PRIx64 " %14" PRIx64 "\n", i, PC, pc_tag, pc_index);

        i = (i + 1) % VPQ_SIZE;
        if (i == 0) phase = !phase;
    }
}