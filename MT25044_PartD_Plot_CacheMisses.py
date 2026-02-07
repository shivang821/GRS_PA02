#!/usr/bin/env python3
# MT25044 - Part D: Cache Misses vs Message Size Plot (All Thread Counts)
# This script plots L1 and LLC cache misses against message size for all three implementations
# with 4 rows (one per thread count: 1, 2, 4, 8) and 2 columns (L1 and LLC)

import matplotlib
matplotlib.use('Agg')  # Use non-interactive backend
import matplotlib.pyplot as plt
import numpy as np
import csv
import os

def get_data_from_csv(filename, target_threads):
    sizes = []
    l1_misses = []
    llc_misses = []
    
    if not os.path.exists(filename):
        print(f"Warning: {filename} not found, returning empty data")
        return [], [], []
        
    try:
        with open(filename, 'r') as f:
            reader = csv.DictReader(f)
            data_points = []
            for row in reader:
                try:
                    t_count = int(row['ThreadCount'])
                    if t_count == target_threads:
                        size = int(row['MessageSize'])
                        l1 = float(row['L1CacheMisses'])
                        llc = float(row['LLCCacheMisses'])
                        data_points.append((size, l1, llc))
                except (ValueError, KeyError):
                    continue
            
            # Sort by message size
            data_points.sort(key=lambda x: x[0])
            
            # Unzip into lists
            if data_points:
                sizes = [x[0] for x in data_points]
                l1_misses = [x[1] for x in data_points]
                llc_misses = [x[2] for x in data_points]
                
    except Exception as e:
        print(f"Error reading {filename}: {e}")
        
    return sizes, l1_misses, llc_misses

# CSV files from Part C
file_a1 = "MT25044_PartC_Results_TwoCopy.csv"
file_a2 = "MT25044_PartC_Results_OneCopy.csv"
file_a3 = "MT25044_PartC_Results_ZeroCopy.csv"

# Thread counts to plot
thread_counts = [1, 2, 4, 8]

# Create figure with 4 rows and 2 columns (L1 and LLC for each thread count)
fig, axes = plt.subplots(4, 2, figsize=(14, 16))
fig.suptitle('Cache Performance Analysis (All Thread Counts)\nMT25044 - GRS PA02', 
             fontsize=16, fontweight='bold', y=0.995)

for idx, thread_count in enumerate(thread_counts):
    # Get data for this thread count
    sizes_a1, l1_misses_twocopy, llc_misses_twocopy = get_data_from_csv(file_a1, thread_count)
    sizes_a2, l1_misses_onecopy, llc_misses_onecopy = get_data_from_csv(file_a2, thread_count)
    sizes_a3, l1_misses_zerocopy, llc_misses_zerocopy = get_data_from_csv(file_a3, thread_count)
    
    # Convert sizes to KB
    if sizes_a1:
        message_sizes_kb = [s/1024 for s in sizes_a1]
    elif sizes_a2:
        message_sizes_kb = [s/1024 for s in sizes_a2]
    elif sizes_a3:
        message_sizes_kb = [s/1024 for s in sizes_a3]
    else:
        message_sizes_kb = []
    
    # L1 Cache Misses subplot (left column)
    ax_l1 = axes[idx, 0]
    if message_sizes_kb and l1_misses_twocopy:
        ax_l1.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in l1_misses_twocopy], 
                   marker='o', linewidth=2, markersize=6, label='Two-Copy', color='#e74c3c')
    if message_sizes_kb and l1_misses_onecopy:
        ax_l1.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in l1_misses_onecopy], 
                   marker='s', linewidth=2, markersize=6, label='One-Copy', color='#3498db')
    if message_sizes_kb and l1_misses_zerocopy:
        ax_l1.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in l1_misses_zerocopy], 
                   marker='^', linewidth=2, markersize=6, label='Zero-Copy', color='#2ecc71')
    
    ax_l1.set_xlabel('Message Size (KB)', fontsize=10, fontweight='bold')
    ax_l1.set_ylabel('L1 Cache Misses (Log)', fontsize=10, fontweight='bold')
    ax_l1.set_title(f'L1 Cache Misses - Thread Count: {thread_count}', fontsize=11, fontweight='bold', pad=8)
    ax_l1.legend(loc='upper left', fontsize=8, framealpha=0.9)
    ax_l1.grid(True, alpha=0.3, linestyle='--')
    ax_l1.set_xscale('log', base=2)
    ax_l1.set_yscale('log')
    
    # LLC Cache Misses subplot (right column)
    ax_llc = axes[idx, 1]
    if message_sizes_kb and llc_misses_twocopy:
        ax_llc.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in llc_misses_twocopy], 
                    marker='o', linewidth=2, markersize=6, label='Two-Copy', color='#e74c3c')
    if message_sizes_kb and llc_misses_onecopy:
        ax_llc.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in llc_misses_onecopy], 
                    marker='s', linewidth=2, markersize=6, label='One-Copy', color='#3498db')
    if message_sizes_kb and llc_misses_zerocopy:
        ax_llc.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in llc_misses_zerocopy], 
                    marker='^', linewidth=2, markersize=6, label='Zero-Copy', color='#2ecc71')
    
    ax_llc.set_xlabel('Message Size (KB)', fontsize=10, fontweight='bold')
    ax_llc.set_ylabel('LLC Misses (Log)', fontsize=10, fontweight='bold')
    ax_llc.set_title(f'LLC Misses - Thread Count: {thread_count}', fontsize=11, fontweight='bold', pad=8)
    ax_llc.legend(loc='upper left', fontsize=8, framealpha=0.9)
    ax_llc.grid(True, alpha=0.3, linestyle='--')
    ax_llc.set_xscale('log', base=2)
    ax_llc.set_yscale('log')

# Tight layout
plt.tight_layout()

# Save plot
output_file = 'MT25044_PartD_CacheMisses_Plot.png'
plt.savefig(output_file, dpi=300, bbox_inches='tight')
print(f"Plot saved as: {output_file}")

# plt.show()
