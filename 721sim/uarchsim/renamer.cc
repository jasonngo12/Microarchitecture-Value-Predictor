#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include "renamer.h"

#include <inttypes.h>
#include <vector>
#include <cassert>
#include <iostream>
using namespace std;



	renamer::renamer(uint64_t n_log_regs, uint64_t n_phys_regs, uint64_t n_branches, uint64_t n_active){
      log_register = n_log_regs;
	  phy_register = n_phys_regs;
	  n_branch = n_branches;
	  this->n_active = n_active;
	  PRF.resize(n_phys_regs, 0);
      PRF_ready.resize(n_phys_regs, true);                 
      AMT.resize(n_log_regs);                       
      RMT.resize(n_log_regs);   
      FreeList.resize(n_phys_regs - n_log_regs); 
      ActiveList.resize(n_active);   //might need to make size bigger 
      branchCheckPt.resize(n_branches);
	  GBM = 0;
	  FLhead = 0;
	  FLtail = 0;
	  ALhead = 0;
	  ALtail = 0;
	  ALheadPhase =false;
	  ALtailPhase = false;
	  FLhead_phase = false;
	  FLtail_phase = true;
	  FLsize = n_phys_regs - n_log_regs;
      
      for(int x = n_log_regs; x<n_phys_regs; x++){
         FreeList[x - n_log_regs] = x;
      }   
	  for(int i = 0; i<n_log_regs; i++){
		AMT[i] = i;
		RMT[i] = i;
	  }
   	}

	bool renamer::stall_reg(uint64_t bundle_dst){
		//printf("stall_reg\r\n");
		uint64_t taken = entriesAvail(FLhead, FLtail, FLhead_phase, FLtail_phase, FreeList.size());
		uint64_t free = FreeList.size() - taken;
		return(free<bundle_dst);
      
  	 }

	bool renamer::stall_branch(uint64_t bundle_branch){
		//printf("stall_branch\r\n");
	  uint64_t branches = 0;
	  for(uint64_t i = 0; i<n_branch; i++){
		if(GBM & (1 << i)){
			branches++;
		}
	  }
	  return ((n_branch - branches) < bundle_branch);
  	}

	uint64_t renamer::get_branch_mask(){ 
		//printf("GBM = %x\r\n", GBM);
		//printf("get_branch_mask\r\n");
		//cout << GBM + "\r\n";
      return GBM;
   	} 
    

	uint64_t renamer::rename_rsrc(uint64_t log_reg){
		//printf("rename_rsrc\r\n");
		/*for(uint64_t i = 0; i <log_register; i++){
			printf("RMT[%d] = %d\r\n", i, RMT[i]);			
		}
		for(uint64_t x = 0; x <log_register; x++){
			printf("AMT[%d] = %d\r\n", x, AMT[x]);			
		}*/
      return RMT[log_reg];
   	}


	uint64_t renamer::rename_rdst(uint64_t log_reg){
		//printf("rename_rdst\r\n");
      //if(FLtail != FLhead || FLhead_phase !=FLtail_phase){
         uint64_t dest = FreeList[FLhead];
		 FLhead++;
		 FLsize--;
		 if(FLhead == FreeList.size()){
			FLhead = 0;
			FLhead_phase = !FLhead_phase;
		 }
		 //increment free list head and tail
		 RMT[log_reg] = dest;
		 //PRF_ready[dest] = false;
         return dest;
      //}
         
   	}

	uint64_t renamer::checkpoint(){
		//#if 0
		//printf("checkpoint\r\n");
		//return 0;
        uint64_t index = 0; //0
        for(uint64_t i = 0; i <n_branch; i++){
        	if(!(GBM & (1<<i))){
               index = i;
               break;               
            }
        }
		assert(index!= -1);
		//assert(numBranch < n_branch);

		//else{
			branchCheckPt[index].GBMCheck = GBM;
			GBM |= (1<<index);
			//branchCheckPt[index].branchID = index;
			//branchCheckPt[i].FreeListCopy = FreeList;
			branchCheckPt[index].FLheadCheck = FLhead;
			branchCheckPt[index].FLhead_phaseCheck = FLhead_phase;
			branchCheckPt[index].RMTCopy = RMT;     
			
			//numBranch++;
			return index;  
		//} 
		//#endif 
		//return 0;   
   	}


	bool renamer::stall_dispatch(uint64_t bundle_inst){
		//printf("stall_dispatch\r\n");
		 uint64_t entries = entriesAvail(ALhead, ALtail, ALheadPhase, ALtailPhase, ActiveList.size());
		 return (entries < bundle_inst);

   	}

	
	uint64_t renamer::dispatch_inst(bool dest_valid, uint64_t log_reg, uint64_t phys_reg, bool load, bool store, bool branch, bool amo, bool csr, uint64_t PC){
	  //printf("dispatch_inst\r\n");
	  //assert(ALentries < n_active);
	  assert(entriesAvail(ALhead, ALtail, ALheadPhase, ALtailPhase, n_active) > 0);
      ActiveList[ALtail].dest_flag = dest_valid;
      ActiveList[ALtail].dest_log_reg = log_reg;      
      ActiveList[ALtail].loadFlag = load;
      ActiveList[ALtail].storeFlag = store;
      ActiveList[ALtail].branchFlag = branch;
      ActiveList[ALtail].amoFlag = amo;
      ActiveList[ALtail].csrFlag = csr;
      ActiveList[ALtail].pc = PC;
	  ActiveList[ALtail].dest_phy_reg = phys_reg; 
	  ActiveList[ALtail].completed = false;      //added this
      ActiveList[ALtail].exception = false;  	//added this   
	  ActiveList[ALtail].loadViolate = false;      //added this
      ActiveList[ALtail].branchMisp = false;  	//added this
	  ActiveList[ALtail].valueMisp = false;      //added this

	  //if(dest_valid){
		//PRF[phys_reg] = false;
	  //}

      //ALentries++;
	  uint64_t tailCopy = ALtail;
	  ALtail++;
	  //check for fullness
	  if(ALtail == n_active){
			ALtail = 0;
			ALtailPhase = !ALtailPhase;
		 }
      return tailCopy;

   	}


	bool renamer::is_ready(uint64_t phys_reg){
		//printf("is_ready\r\n");
		return(PRF_ready[phys_reg]);			
   	}


	void renamer::clear_ready(uint64_t phys_reg){
		//printf("clear_ready\r\n");
      	PRF_ready[phys_reg] = false;
   	}



	uint64_t renamer::read(uint64_t phys_reg){
		//printf("read\r\n");
      return PRF[phys_reg];
   	}

	void renamer::set_ready(uint64_t phys_reg){
		//printf("set_ready %d\r\n", uint64_t(PRF_ready[phys_reg]));
		//if(PRF_ready[phys_reg] == false){
			PRF_ready[phys_reg] = true;
		//}
      		
   	}


	void renamer::write(uint64_t phys_reg, uint64_t value){
		//printf("write\r\n");
      PRF[phys_reg] = value;
   	}


	void renamer::set_complete(uint64_t AL_index){
		//printf("set_complete\r\n");
      ActiveList[AL_index].completed = true;
   	}


	void renamer::resolve(uint64_t AL_index, uint64_t branch_ID, bool correct){
     //#if 0
	  //printf("resolve\r\n");
	  if (correct) {
		//printf("correct-resolve\r\n");
		//GBM = branchCheckPt[branch_ID].GBMCheck & ~(1 << branch_ID);
		GBM &= ~(1 << branch_ID);
		for(int i = 0; i<branchCheckPt.size(); i++){
			branchCheckPt[i].GBMCheck &= ~(1 << branch_ID);
		}      
      }

	  else{
		RMT = branchCheckPt[branch_ID].RMTCopy;
        FLhead = branchCheckPt[branch_ID].FLheadCheck;
        FLhead_phase = branchCheckPt[branch_ID].FLhead_phaseCheck;
		uint64_t tmptail = AL_index+1;

		if(tmptail >= n_active){
			tmptail = 0;
		}
		if(tmptail>ALhead){
			ALtailPhase = ALheadPhase;
		}
		else{
			ALtailPhase = !ALheadPhase;
		}
		ALtail = tmptail;
		//printf("incorrect-resolve\r\n");
		//GBM &= ~(1 << branch_ID);
		GBM = branchCheckPt[branch_ID].GBMCheck & ~(1 << branch_ID);
		for(int i = 0; i<branchCheckPt.size(); i++){
			branchCheckPt[i].GBMCheck &= ~(1 << branch_ID);
		}

	  }
      //assert(numBranch > 0);
      //numBranch--;
	  //#endif
   }


	bool renamer::precommit(bool &completed,
                       bool &exception, bool &load_viol, bool &br_misp, bool &val_misp,
	               bool &load, bool &store, bool &branch, bool &amo, bool &csr,
		       uint64_t &PC){
				//printf("precommit\r\n");
				
				//assert(!(ALhead == ALtail && ALheadPhase == ALtailPhase));  //added this
			if(((ALhead == ALtail) && (ALheadPhase == ALtailPhase))){
				
               return false;
			}

			   completed = ActiveList[ALhead].completed;
			   exception = ActiveList[ALhead].exception;
			   load_viol = ActiveList[ALhead].loadViolate;
			   br_misp = ActiveList[ALhead].branchMisp;
			   val_misp = ActiveList[ALhead].valueMisp;
			   load = ActiveList[ALhead].loadFlag;
			   store = ActiveList[ALhead].storeFlag;
			   branch = ActiveList[ALhead].branchFlag;
			   amo = ActiveList[ALhead].amoFlag;
			   csr = ActiveList[ALhead].csrFlag;
			   PC = ActiveList[ALhead].pc;
			   return true;

			
               
    }


	void renamer::commit(){
		//printf("commit\r\n");
		//printf("ALentries: %d, ALhead: %d, ALtail: %d\r\n", ALentries, ALhead, ALtail);
		//printf("FLhead: %d, FLtail: %d\r\n", FLhead, FLtail);


      assert(!((ALhead == ALtail) && (ALheadPhase == ALtailPhase)));    //added this
      assert(ActiveList[ALhead].completed);
      assert(!ActiveList[ALhead].exception);
      assert(!ActiveList[ALhead].loadViolate);
      //active and free list operations
	  static int count = 0;
	  count++;
	  //printf("count :%d\n", count);
	  if(ActiveList[ALhead].dest_flag){ // && FLsize != 0
	  	//assert(FLsize != FreeList.size());
		//free the physical register into free list
		FreeList[FLtail] = AMT[ActiveList[ALhead].dest_log_reg]; 		 //switch w line below?
		AMT[ActiveList[ALhead].dest_log_reg] = ActiveList[ALhead].dest_phy_reg;						
		

		FLtail++;
		FLsize++;
		if(FLtail == FreeList.size()){
			FLtail = 0;
			FLtail_phase = !FLtail_phase;
		}
		
	  }

	  //incrementing rail pointer
      
	  ALhead++;
	  //check for fullness
	  if(ALhead == n_active){
			ALhead = 0;
			ALheadPhase = !ALheadPhase;
		 }
	  //ALentries--;
	  //assert(ALentries>=0);

   }


	void renamer::squash(){
		//printf("squash\r\n");
		//squash active list
		ALhead = ALtail;
		//ALentries = 0;
		ALheadPhase = ALtailPhase;

		//squash free list
		FLhead = FLtail;
		FLhead_phase = !FLtail_phase;

		//reset GBM
		GBM = 0;

		//reset RMT 
		RMT = AMT;
		
	}


	void renamer::set_exception(uint64_t AL_index){
		//printf("set_exception\r\n");
      ActiveList[AL_index].exception = true;
   	}
	void renamer::set_load_violation(uint64_t AL_index){
		//printf("set_violation\r\n");
      ActiveList[AL_index].loadViolate = true;
   	}
	void renamer::set_branch_misprediction(uint64_t AL_index){
		//printf("set_branch_misprediction\r\n");
      ActiveList[AL_index].branchMisp = true;
   	}
	void renamer::set_value_misprediction(uint64_t AL_index){
		//printf("set_value_misprediction\r\n");
      ActiveList[AL_index].valueMisp = true;
   	}

	bool renamer::get_exception(uint64_t AL_index){
		//printf("get_exception\r\n");
      return ActiveList[AL_index].exception;
   	}

	uint64_t renamer::entriesAvail(uint64_t head, uint64_t tail, bool headPhase, bool tailPhase, uint64_t size){
		if(tail>head) return (size-(tail-head));
		else if(head>tail) return (head-tail);
		else if(head==tail && headPhase!=tailPhase) return (0);
		else return (size);
	}





