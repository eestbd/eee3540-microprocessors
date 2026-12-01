#include "header.h"
#include "ftl.h"
#include "nand_command.h"
#include <chrono>

FTL_t* ftl; // modified 2011.11.11
FTL_log_t* ftl_log;
int erase_counter[NUM_OF_TOTAL_BLOCK];

uint count_nand_program;
uint count_nand_read;
uint count_nand_erase;
uint number_of_free_block=NUM_OF_LOG_BLOCK;
int main()
{
	uint LSA, length, operation;
	uint Operation_Count = 0;
	FILE *trace_in, *result_out;
	char* data; // modified 2011.11.11
	int i;

	


	trace_in = fopen("trace_input.txt", "r");
	if(trace_in == NULL){
		perror("trace_input.txt");
		return EXIT_FAILURE;
	}
	result_out = fopen("result.txt", "w");
	if(result_out == NULL){
		perror("result.txt");
		fclose(trace_in);
		return EXIT_FAILURE;
	}
	/////////////////////////////////////////////////////your input file

	
	initialization(); // modified 2011.11.11
	init_NAND();
	
	const auto start = std::chrono::steady_clock::now();

	int cnt=0;
	while(fscanf(trace_in, "%u\t%u\t%u", &LSA, &length, &operation) != EOF){
		cnt++;

		//if(cnt++ == 2) break;
		data = (char*)malloc(sizeof(char)*length+1);  // modified 2011.11.11
//		data = new char[length+1];
		if(operation == 0){ // if operation is write
			int i;
			fscanf(trace_in,"\t");
			for(i=0; i<length; i++){
				fscanf(trace_in,"%c",&data[i]);
			}
			data[length] = '\0';
			fscanf(trace_in,"\n");
		}
		else{
			fscanf(trace_in,"\n");
		}

		FTL_Run(LSA, length, operation, data);

		if(operation == 1){ // if operation is read
			printf( "%s\n",data);
			fprintf(result_out, "%s\n",data);
		}
		Operation_Count++;
		if(cnt%100==0)
			printf("%d th command \n",cnt);
		free(data);  // modified 2011.11.11
		//delete data;
	}

	const auto end = std::chrono::steady_clock::now();
	const double elapsed_ms = std::chrono::duration<double, std::milli>(end - start).count();
	
	free(ftl);  // modified 2011.11.11

	fclose(trace_in);
	fclose(result_out);

	double run1 = (double)count_nand_program * (double)tPROG;
	double run2 = count_nand_read * tR;
	double run3 = count_nand_erase * tBERS;
	double total_run = run1+run2+run3;
	


	FILE *fp_er = fopen("erase_count.txt","w");
	if(fp_er == NULL){
		perror("erase_count.txt");
		return EXIT_FAILURE;
	}
	
	double average_erase = count_nand_erase/NUM_OF_TOTAL_BLOCK;
	double variation=0;
	for(i=0; i<NUM_OF_TOTAL_BLOCK; i++){
		fprintf(fp_er,"pba : %d\t%d\n", i, erase_counter[i]);
		variation += ((erase_counter[i]-average_erase)*(erase_counter[i]-average_erase));
	}
	
	variation /= NUM_OF_TOTAL_BLOCK;
	FILE *fp_wear = fopen("wear-leveling.txt","w");
	if(fp_wear == NULL){
		perror("wear-leveling.txt");
		fclose(fp_er);
		return EXIT_FAILURE;
	}

	fprintf(fp_wear,"Running Time: %4.3f ms\n", elapsed_ms);
	fprintf(fp_wear,"Variation of erase count : %lf \n",variation);
	fprintf(fp_wear,"Total # of program:	%u \t running time: %lf\n", count_nand_program, run1);
	fprintf(fp_wear,"Total # of read:	%u \t running time: %lf\n", count_nand_read, run2);
	fprintf(fp_wear,"Total # of erase:	%u \t running time: %lf\n", count_nand_erase, run3);

	printf("Running Time: %4.3f ms\n", elapsed_ms);
	printf("Variation of erase count : %lf \n",variation);
	printf("Total # of program:	%u \t running time: %lf\n", count_nand_program, run1);
	printf("Total # of read:	%u \t running time: %lf\n", count_nand_read, run2);
	printf("Total # of erase:	%u \t running time: %lf\n", count_nand_erase, run3);

	


	
	fclose(fp_er);
	fclose(fp_wear);
	
	return 0;
}