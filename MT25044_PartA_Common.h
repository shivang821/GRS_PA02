// MT25044 - Common header file for network I/O analysis
// This file contains the message structure with 8 dynamically allocated string
// fields and common utilities used across all implementations

#ifndef COMMON_H
#define COMMON_H

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

// Message structure with 8 dynamically allocated string fields
typedef struct {
  char *field1;
  char *field2;
  char *field3;
  char *field4;
  char *field5;
  char *field6;
  char *field7;
  char *field8;
  size_t field1_len;
  size_t field2_len;
  size_t field3_len;
  size_t field4_len;
  size_t field5_len;
  size_t field6_len;
  size_t field7_len;
  size_t field8_len;
} Message;

// Statistics structure for profiling
typedef struct {
  atomic_uint_fast64_t bytes_transferred;
  atomic_uint_fast64_t messages_sent;
  atomic_uint_fast64_t total_latency_us;
  struct timespec start_time;
  struct timespec end_time;
} Stats;

// Global statistics
extern Stats global_stats;

// Helper function to get current time in nanoseconds
static inline uint64_t get_time_ns(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

// Helper function to calculate time difference in microseconds
static inline uint64_t timespec_diff_us(struct timespec *start,
                                        struct timespec *end) {
  uint64_t start_ns =
      (uint64_t)start->tv_sec * 1000000000ULL + (uint64_t)start->tv_nsec;
  uint64_t end_ns =
      (uint64_t)end->tv_sec * 1000000000ULL + (uint64_t)end->tv_nsec;
  return (end_ns - start_ns) / 1000;
}

// Function to allocate and initialize a message
Message *allocate_message(size_t total_size) {
  Message *msg = (Message *)malloc(sizeof(Message));
  if (!msg)
    return NULL;

  // Divide total size equally among 8 fields
  size_t field_size = total_size / 8;

  // Allocate heap memory for each field
  msg->field1 = (char *)malloc(field_size);
  msg->field2 = (char *)malloc(field_size);
  msg->field3 = (char *)malloc(field_size);
  msg->field4 = (char *)malloc(field_size);
  msg->field5 = (char *)malloc(field_size);
  msg->field6 = (char *)malloc(field_size);
  msg->field7 = (char *)malloc(field_size);
  msg->field8 = (char *)malloc(field_size);

  msg->field1_len = field_size;
  msg->field2_len = field_size;
  msg->field3_len = field_size;
  msg->field4_len = field_size;
  msg->field5_len = field_size;
  msg->field6_len = field_size;
  msg->field7_len = field_size;
  msg->field8_len = field_size;

  // Fill with dummy data
  memset(msg->field1, 'A', field_size);
  memset(msg->field2, 'B', field_size);
  memset(msg->field3, 'C', field_size);
  memset(msg->field4, 'D', field_size);
  memset(msg->field5, 'E', field_size);
  memset(msg->field6, 'F', field_size);
  memset(msg->field7, 'G', field_size);
  memset(msg->field8, 'H', field_size);

  return msg;
}

// Function to free message memory
void free_message(Message *msg) {
  if (msg) {
    free(msg->field1);
    free(msg->field2);
    free(msg->field3);
    free(msg->field4);
    free(msg->field5);
    free(msg->field6);
    free(msg->field7);
    free(msg->field8);
    free(msg);
  }
}

// Serialize message for sending (used in two-copy implementation)
size_t serialize_message(const Message *msg, char *buffer) {
  size_t offset = 0;

  // Copy field lengths
  memcpy(buffer + offset, &msg->field1_len, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(buffer + offset, &msg->field2_len, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(buffer + offset, &msg->field3_len, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(buffer + offset, &msg->field4_len, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(buffer + offset, &msg->field5_len, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(buffer + offset, &msg->field6_len, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(buffer + offset, &msg->field7_len, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(buffer + offset, &msg->field8_len, sizeof(size_t));
  offset += sizeof(size_t);

  // Copy field data
  memcpy(buffer + offset, msg->field1, msg->field1_len);
  offset += msg->field1_len;
  memcpy(buffer + offset, msg->field2, msg->field2_len);
  offset += msg->field2_len;
  memcpy(buffer + offset, msg->field3, msg->field3_len);
  offset += msg->field3_len;
  memcpy(buffer + offset, msg->field4, msg->field4_len);
  offset += msg->field4_len;
  memcpy(buffer + offset, msg->field5, msg->field5_len);
  offset += msg->field5_len;
  memcpy(buffer + offset, msg->field6, msg->field6_len);
  offset += msg->field6_len;
  memcpy(buffer + offset, msg->field7, msg->field7_len);
  offset += msg->field7_len;
  memcpy(buffer + offset, msg->field8, msg->field8_len);
  offset += msg->field8_len;

  return offset;
}

// Deserialize message (used in two-copy implementation)
Message *deserialize_message(const char *buffer, size_t buffer_size) {
  Message *msg = (Message *)malloc(sizeof(Message));
  if (!msg)
    return NULL;

  size_t offset = 0;

  // Read field lengths
  memcpy(&msg->field1_len, buffer + offset, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(&msg->field2_len, buffer + offset, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(&msg->field3_len, buffer + offset, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(&msg->field4_len, buffer + offset, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(&msg->field5_len, buffer + offset, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(&msg->field6_len, buffer + offset, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(&msg->field7_len, buffer + offset, sizeof(size_t));
  offset += sizeof(size_t);
  memcpy(&msg->field8_len, buffer + offset, sizeof(size_t));
  offset += sizeof(size_t);

  // Allocate and read field data
  msg->field1 = (char *)malloc(msg->field1_len);
  memcpy(msg->field1, buffer + offset, msg->field1_len);
  offset += msg->field1_len;

  msg->field2 = (char *)malloc(msg->field2_len);
  memcpy(msg->field2, buffer + offset, msg->field2_len);
  offset += msg->field2_len;

  msg->field3 = (char *)malloc(msg->field3_len);
  memcpy(msg->field3, buffer + offset, msg->field3_len);
  offset += msg->field3_len;

  msg->field4 = (char *)malloc(msg->field4_len);
  memcpy(msg->field4, buffer + offset, msg->field4_len);
  offset += msg->field4_len;

  msg->field5 = (char *)malloc(msg->field5_len);
  memcpy(msg->field5, buffer + offset, msg->field5_len);
  offset += msg->field5_len;

  msg->field6 = (char *)malloc(msg->field6_len);
  memcpy(msg->field6, buffer + offset, msg->field6_len);
  offset += msg->field6_len;

  msg->field7 = (char *)malloc(msg->field7_len);
  memcpy(msg->field7, buffer + offset, msg->field7_len);
  offset += msg->field7_len;

  msg->field8 = (char *)malloc(msg->field8_len);
  memcpy(msg->field8, buffer + offset, msg->field8_len);
  offset += msg->field8_len;

  return msg;
}

// Calculate throughput in Gbps
double calculate_throughput(uint64_t bytes, double duration_seconds) {
  if (duration_seconds == 0)
    return 0.0;
  return (bytes * 8.0) / (duration_seconds * 1e9);
}

// Calculate average latency in microseconds
double calculate_avg_latency(uint64_t total_latency_us, uint64_t num_messages) {
  if (num_messages == 0)
    return 0.0;
  return (double)total_latency_us / num_messages;
}

#endif // COMMON_H
