/**
 * EECS3221 - Project 2 - Memory Management Unit (MMU)
 * * This program simulates a memory management unit including:
 * - Address translation (Logical -> Physical)
 * - TLB (Translation Lookaside Buffer) with FIFO replacement
 * - Page Table 
 * - Demand Paging from a Backing Store
 * - LRU Page Replacement (for Phase 2)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Constants
#define PAGE_SIZE 256
#define PAGE_TABLE_SIZE 256
#define TLB_SIZE 16
#define FRAME_SIZE 256
#define BUFFER_SIZE 256

// Global Variables for Statistics
int total_addresses = 0;
int page_faults = 0;
int tlb_hits = 0;

// Structures
typedef struct {
    int page_number;
    int frame_number;
} TLBEntry;

typedef struct {
    int frame_number;
    int valid; // 1 if valid, 0 if invalid
} PageTableEntry;

// Hardware Simulation Components
TLBEntry tlb[TLB_SIZE];
PageTableEntry page_table[PAGE_TABLE_SIZE];

// Physical Memory: 
// The max size is 65536 bytes (256 frames * 256 bytes)
// But we will simulate it as a 2D array [num_frames][frame_size] for easier management
char **physical_memory; 
int num_frames; // Will be determined by argv[1] (256 or 128)

// Management Variables
int tlb_fifo_idx = 0;           // Points to the next TLB entry to replace (FIFO)
int next_free_frame = 0;        // Keeps track of the next available free frame
int *frame_usage_counter;       // Array to track LRU for each frame
int global_time_counter = 0;    // Simulates time for LRU
int *frame_to_page_map;         // Reverse mapping: keeps track of which Page is in which Frame (crucial for eviction)

// Function Prototypes
void initialize_system(int frames);
int get_page_from_tlb(int page_number);
void update_tlb(int page_number, int frame_number);
void handle_page_fault(int page_number, const char *backing_store_file);
int get_free_frame_or_lru();
void cleanup_system();

int main(int argc, char *argv[]) {
    if (argc < 4) {
        printf("Usage: ./mmu <mem_size> <backing_store> <input_file>\n");
        return 1;
    }

    // 1. Parse Arguments
    num_frames = atoi(argv[1]);
    const char *backing_store_filename = argv[2];
    const char *input_filename = argv[3];

    // 2. Initialize Hardware
    initialize_system(num_frames);

    // 3. Open Input and Output Files
    FILE *input_fp = fopen(input_filename, "r");
    if (!input_fp) {
        perror("Error opening input file");
        return 1;
    }

    // Determine output filename based on memory size
    char output_filename[20];
    sprintf(output_filename, "output%d.csv", num_frames);
    FILE *output_fp = fopen(output_filename, "w");
    if (!output_fp) {
        perror("Error opening output file");
        fclose(input_fp);
        return 1;
    }

    // 4. Main Simulation Loop
    int logical_address;
    while (fscanf(input_fp, "%d", &logical_address) != EOF) {
        total_addresses++;
        global_time_counter++; // Increment time for LRU tracking

        // Extract Page Number and Offset
        // Mask: 0xFFFF to ensure 16-bit. 
        // Page: Bits 8-15 (>> 8)
        // Offset: Bits 0-7 (& 0xFF)
        int page_number = (logical_address >> 8) & 0xFF;
        int offset = logical_address & 0xFF;

        // Step A: Check TLB
        int frame_number = get_page_from_tlb(page_number);

        // Step B: If TLB Miss, Check Page Table
        if (frame_number == -1) {
            if (page_table[page_number].valid) {
                // Page Table Hit
                frame_number = page_table[page_number].frame_number;
            } else {
                // Page Fault
                page_faults++;
                handle_page_fault(page_number, backing_store_filename);
                frame_number = page_table[page_number].frame_number;
            }
            
            // Update TLB after retrieving frame from PT or Backing Store
            update_tlb(page_number, frame_number);
        }

        // Update LRU counter for this frame
        frame_usage_counter[frame_number] = global_time_counter;

        // Calculate Physical Address
        int physical_address = (frame_number * 256) + offset;
        
        // Read Value (Signed Byte)
        char value = physical_memory[frame_number][offset];

        // Output to CSV
        fprintf(output_fp, "%d,%d,%d\n", logical_address, physical_address, value);
    }

    // 5. Print Statistics
    float fault_rate = (float)page_faults / total_addresses * 100.0;
    float tlb_hit_rate = (float)tlb_hits / total_addresses * 100.0;
    
    // Detailed output to console (optional but helpful)
    printf("Phase %d (Frames: %d)\n", (num_frames == 256 ? 1 : 2), num_frames);
    printf("Page Faults: %d\n", page_faults);
    printf("TLB Hits: %d\n", tlb_hits);
    
    // Required output format appended to CSV
    // FIX: Changed capitalization and added trailing comma to match correct CSV
    fprintf(output_fp, "Page Faults Rate,%.2f%%,\n", fault_rate);
    fprintf(output_fp, "TLB Hits Rate,%.2f%%,", tlb_hit_rate); 
    // Note: removed \n from the very last line to match standard diff behavior if needed, 
    // but typically \n is fine. The crucial part is the text and comma.

    // Cleanup
    fclose(input_fp);
    fclose(output_fp);
    cleanup_system();

    return 0;
}

/**
 * Initializes TLB, Page Table, and allocates Physical Memory
 */
void initialize_system(int frames) {
    // Init TLB
    for (int i = 0; i < TLB_SIZE; i++) {
        tlb[i].page_number = -1; // -1 indicates empty
        tlb[i].frame_number = -1;
    }

    // Init Page Table
    for (int i = 0; i < PAGE_TABLE_SIZE; i++) {
        page_table[i].valid = 0;
    }

    // Allocate Physical Memory (2D array of frames)
    physical_memory = (char **)malloc(frames * sizeof(char *));
    for (int i = 0; i < frames; i++) {
        physical_memory[i] = (char *)malloc(FRAME_SIZE * sizeof(char));
    }

    // Init Management Arrays
    frame_usage_counter = (int *)calloc(frames, sizeof(int));
    frame_to_page_map = (int *)malloc(frames * sizeof(int));
    
    // Initialize reverse map to -1
    for(int i=0; i<frames; i++) {
        frame_to_page_map[i] = -1;
    }
}

/**
 * Checks TLB for page number. Returns frame number if hit, -1 if miss.
 */
int get_page_from_tlb(int page_number) {
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlb[i].page_number == page_number) {
            tlb_hits++;
            return tlb[i].frame_number;
        }
    }
    return -1;
}

/**
 * Updates TLB using FIFO replacement policy.
 */
void update_tlb(int page_number, int frame_number) {
    // Check if it's already there (shouldn't be, but good practice)
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlb[i].page_number == page_number) return;
    }

    // FIFO Replacement
    tlb[tlb_fifo_idx].page_number = page_number;
    tlb[tlb_fifo_idx].frame_number = frame_number;

    // Move index circular
    tlb_fifo_idx = (tlb_fifo_idx + 1) % TLB_SIZE;
}

/**
 * Handles logic to find a frame (Free or Victim) and read from Backing Store
 */
void handle_page_fault(int page_number, const char *backing_store_file) {
    // 1. Find a frame (Either a fresh free one, or an LRU victim)
    int frame_idx = get_free_frame_or_lru();

    // 2. Open Backing Store
    FILE *bs = fopen(backing_store_file, "rb");
    if (!bs) {
        perror("Error opening backing store");
        exit(1);
    }

    // 3. Seek to the specific page
    if (fseek(bs, page_number * PAGE_SIZE, SEEK_SET) != 0) {
        perror("Error seeking in backing store");
    }

    // 4. Read into the chosen physical memory frame
    if (fread(physical_memory[frame_idx], sizeof(char), PAGE_SIZE, bs) != PAGE_SIZE) {
        perror("Error reading from backing store");
    }
    fclose(bs);

    // 5. If we evicted a page (LRU), we must update the Page Table to say the old page is invalid
    int old_page = frame_to_page_map[frame_idx];
    if (old_page != -1) {
        page_table[old_page].valid = 0; // Invalidate the old page
        
        // Note: We don't need to remove it from TLB explicitly here because 
        // the project constraints are simple, but in a real OS we would flush the TLB entry.
        // However, if the old page is still in TLB, it points to this frame, which now holds new data.
        // For correctness, we should scan TLB and invalidate if present.
        for(int i=0; i<TLB_SIZE; i++) {
            if(tlb[i].page_number == old_page) {
                tlb[i].page_number = -1; // Invalidate TLB entry
                tlb[i].frame_number = -1;
            }
        }
    }

    // 6. Update Mapping
    page_table[page_number].frame_number = frame_idx;
    page_table[page_number].valid = 1;
    frame_to_page_map[frame_idx] = page_number; // Update reverse map
}

/**
 * Returns the index of a free frame. 
 * If no frames are free, runs LRU algorithm to find a victim.
 */
int get_free_frame_or_lru() {
    // Phase 1 Logic: If there is still space in memory
    if (next_free_frame < num_frames) {
        int frame = next_free_frame;
        next_free_frame++;
        return frame;
    }

    // Phase 2 Logic: Memory is full, find LRU victim
    // We look for the frame with the SMALLEST `frame_usage_counter` value
    int lru_frame = 0;
    int min_time = frame_usage_counter[0];

    for (int i = 1; i < num_frames; i++) {
        if (frame_usage_counter[i] < min_time) {
            min_time = frame_usage_counter[i];
            lru_frame = i;
        }
    }

    return lru_frame;
}

/**
 * Frees allocated memory
 */
void cleanup_system() {
    for (int i = 0; i < num_frames; i++) {
        free(physical_memory[i]);
    }
    free(physical_memory);
    free(frame_usage_counter);
    free(frame_to_page_map);
}