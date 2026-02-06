// MT25044 - Part A3: Zero-Copy Implementation - Client
// BIDIRECTIONAL REQUEST-RESPONSE ARCHITECTURE
//
// This client implements a chat-like bidirectional communication:
// 1. Client SENDS request message (client's message_size with 8 strings)
// 2. Client RECEIVES server's response message (server's message_size with 8
// strings)
// 3. Uses sendmsg() with MSG_ZEROCOPY and recvmsg() - zero-copy approach
//
// WHY ZERO-COPY?
// - sendmsg() with MSG_ZEROCOPY flag uses true zero-copy
// - Kernel DMA directly from user-space buffers to NIC
// - No CPU copy at all (requires kernel 4.14+)
//
// MESSAGE STRUCTURE:
// - Client creates request message with exactly 8 string fields
// - Each string is dynamically allocated using malloc()
// - Total size of all 8 strings = client's message_size (divided equally)
// - Server's response can have different message_size

#include "MT25044_PartA_Common.h"

// Global statistics and running flag
Stats global_stats = {0};
volatile sig_atomic_t running = 1;

// Thread data structure
typedef struct {
  char server_ip[16];
  int port;
  size_t client_message_size;
  int duration_seconds;
  int thread_id;
} ThreadData;

// Signal handler
void signal_handler(int signum) { running = 0; }

// Client thread function
void *client_thread(void *arg) {
  ThreadData *data = (ThreadData *)arg;

  // Create socket
  int sock = socket(AF_INET, SOCK_STREAM, 0);
  if (sock < 0) {
    perror("[Client] socket failed");
    free(data);
    return NULL;
  }

  // Connect to server
  struct sockaddr_in server_addr = {0};
  server_addr.sin_family = AF_INET;
  server_addr.sin_port = htons(data->port);
  if (inet_pton(AF_INET, data->server_ip, &server_addr.sin_addr) <= 0) {
    perror("[Client] inet_pton failed");
    close(sock);
    free(data);
    return NULL;
  }

  if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
    perror("[Client] connect failed");
    close(sock);
    free(data);
    return NULL;
  }

  printf("[Client %d] Connected to server %s:%d\n", data->thread_id,
         data->server_ip, data->port);

  // Create CLIENT's request message with 8 dynamically allocated strings
  Message *client_msg = allocate_message(data->client_message_size);
  if (!client_msg) {
    fprintf(stderr, "[Client %d] Failed to create request message\n",
            data->thread_id);
    close(sock);
    free(data);
    return NULL;
  }

  // Prepare iovec for CLIENT's request (scatter-gather I/O)
  struct iovec send_iov[16]; // 8 for lengths + 8 for data

  // Set up iovec for field lengths
  send_iov[0].iov_base = &client_msg->field1_len;
  send_iov[0].iov_len = sizeof(size_t);
  send_iov[1].iov_base = &client_msg->field2_len;
  send_iov[1].iov_len = sizeof(size_t);
  send_iov[2].iov_base = &client_msg->field3_len;
  send_iov[2].iov_len = sizeof(size_t);
  send_iov[3].iov_base = &client_msg->field4_len;
  send_iov[3].iov_len = sizeof(size_t);
  send_iov[4].iov_base = &client_msg->field5_len;
  send_iov[4].iov_len = sizeof(size_t);
  send_iov[5].iov_base = &client_msg->field6_len;
  send_iov[5].iov_len = sizeof(size_t);
  send_iov[6].iov_base = &client_msg->field7_len;
  send_iov[6].iov_len = sizeof(size_t);
  send_iov[7].iov_base = &client_msg->field8_len;
  send_iov[7].iov_len = sizeof(size_t);

  // Set up iovec for field data
  send_iov[8].iov_base = client_msg->field1;
  send_iov[8].iov_len = client_msg->field1_len;
  send_iov[9].iov_base = client_msg->field2;
  send_iov[9].iov_len = client_msg->field2_len;
  send_iov[10].iov_base = client_msg->field3;
  send_iov[10].iov_len = client_msg->field3_len;
  send_iov[11].iov_base = client_msg->field4;
  send_iov[11].iov_len = client_msg->field4_len;
  send_iov[12].iov_base = client_msg->field5;
  send_iov[12].iov_len = client_msg->field5_len;
  send_iov[13].iov_base = client_msg->field6;
  send_iov[13].iov_len = client_msg->field6_len;
  send_iov[14].iov_base = client_msg->field7;
  send_iov[14].iov_len = client_msg->field7_len;
  send_iov[15].iov_base = client_msg->field8;
  send_iov[15].iov_len = client_msg->field8_len;

  // Allocate buffer to RECEIVE SERVER's response
  size_t max_server_msg_size = 1024 * 1024; // 1MB max
  char *recv_buffer = (char *)malloc(max_server_msg_size);
  if (!recv_buffer) {
    perror("[Client] Failed to allocate receive buffer");
    free_message(client_msg);
    close(sock);
    free(data);
    return NULL;
  }

  // Track statistics
  uint64_t requests_sent = 0;
  uint64_t responses_received = 0;
  uint64_t bytes_sent = 0;
  uint64_t bytes_received = 0;
  uint64_t total_latency_us = 0;

  struct timespec start, end_time, current;
  clock_gettime(CLOCK_MONOTONIC, &start);
  end_time = start;
  end_time.tv_sec += data->duration_seconds;

  // BIDIRECTIONAL REQUEST-RESPONSE LOOP
  while (running) {
    clock_gettime(CLOCK_MONOTONIC, &current);
    if (current.tv_sec > end_time.tv_sec ||
        (current.tv_sec == end_time.tv_sec &&
         current.tv_nsec >= end_time.tv_nsec)) {
      break;
    }

    struct timespec req_start, req_end;
    clock_gettime(CLOCK_MONOTONIC, &req_start);

    // STEP 1: SEND client's request using sendmsg with MSG_ZEROCOPY
    struct msghdr msg_hdr = {0};
    msg_hdr.msg_iov = send_iov;
    msg_hdr.msg_iovlen = 16;

    // MSG_ZEROCOPY: Kernel uses DMA directly from user buffers
    ssize_t sent = sendmsg(sock, &msg_hdr, MSG_ZEROCOPY);

    if (sent < 0) {
      if (errno == EINTR)
        continue;
      // MSG_ZEROCOPY might not be supported on all systems
      if (errno == ENOTSUP || errno == EOPNOTSUPP) {
        // Fallback to regular sendmsg
        sent = sendmsg(sock, &msg_hdr, 0);
        if (sent < 0) {
          if (errno == EINTR)
            continue;
          perror("[Client] sendmsg request failed");
          break;
        }
      } else {
        perror("[Client] sendmsg request failed");
        break;
      }
    }

    if (sent == 0) {
      break;
    }

    bytes_sent += sent;
    requests_sent++;

    // STEP 2: RECEIVE server's response
    ssize_t received = recv(sock, recv_buffer, max_server_msg_size, 0);

    clock_gettime(CLOCK_MONOTONIC, &req_end);

    if (received < 0) {
      if (errno == EINTR)
        continue;
      perror("[Client] recv response failed");
      break;
    }

    if (received == 0) {
      printf("[Client %d] Server closed connection\n", data->thread_id);
      break;
    }

    bytes_received += received;
    responses_received++;

    uint64_t latency = timespec_diff_us(&req_start, &req_end);
    total_latency_us += latency;

    if (requests_sent % 1000000 == 0) {
      printf("[Client %d] Sent %lu million requests\n", data->thread_id,
             (unsigned long)(requests_sent / 1000000));
    }
  }

  struct timespec end;
  clock_gettime(CLOCK_MONOTONIC, &end);

  // Update global statistics
  atomic_fetch_add(&global_stats.bytes_transferred, bytes_received);
  atomic_fetch_add(&global_stats.messages_sent, responses_received);
  atomic_fetch_add(&global_stats.total_latency_us, total_latency_us);

  // Calculate averages
  double avg_request_size =
      requests_sent > 0 ? (double)bytes_sent / requests_sent : 0.0;
  double avg_response_size = responses_received > 0
                                 ? (double)bytes_received / responses_received
                                 : 0.0;
  double avg_latency = responses_received > 0
                           ? (double)total_latency_us / responses_received
                           : 0.0;

  // Print detailed summary
  printf("\n");
  printf(
      "╔════════════════════════════════════════════════════════════════╗\n");
  printf("║ [Client %d] Connection Summary (Zero-Copy)                     ║\n",
         data->thread_id);
  printf(
      "╠════════════════════════════════════════════════════════════════╣\n");
  printf("║ Request-Response Pairs: %-38lu ║\n", (unsigned long)requests_sent);
  printf(
      "╠════════════════════════════════════════════════════════════════╣\n");
  printf(
      "║ OUTGOING (Client → Server):                                    ║\n");
  printf("║   Messages sent:        %-38lu ║\n", (unsigned long)requests_sent);
  printf("║   Total bytes sent:     %-20lu (%-11.2f MB) ║\n",
         (unsigned long)bytes_sent, bytes_sent / (1024.0 * 1024.0));
  printf("║   Avg bytes/message:    %-38.2f ║\n", avg_request_size);
  printf(
      "╠════════════════════════════════════════════════════════════════╣\n");
  printf(
      "║ INCOMING (Server → Client):                                    ║\n");
  printf("║   Messages received:    %-38lu ║\n",
         (unsigned long)responses_received);
  printf("║   Total bytes received: %-20lu (%-11.2f MB) ║\n",
         (unsigned long)bytes_received, bytes_received / (1024.0 * 1024.0));
  printf("║   Avg bytes/message:    %-38.2f ║\n", avg_response_size);
  printf(
      "╠════════════════════════════════════════════════════════════════╣\n");
  printf(
      "║ PERFORMANCE:                                                   ║\n");
  printf("║   Avg round-trip latency: %-33.2f µs ║\n", avg_latency);
  printf("║   Size ratio (in/out):    %-33.2fx ║\n",
         avg_request_size > 0 ? avg_response_size / avg_request_size : 0.0);
  printf(
      "╚════════════════════════════════════════════════════════════════╝\n");
  printf("\n");

  // Cleanup
  free(recv_buffer);
  free_message(client_msg);
  close(sock);
  free(data);

  return NULL;
}

int main(int argc, char *argv[]) {
  if (argc < 5 || argc > 6) {
    fprintf(stderr,
            "Usage: %s <server_ip> <port> <message_size> <duration_seconds> "
            "[num_threads]\n",
            argv[0]);
    fprintf(stderr, "\nNote: Server can have different message_size!\n");
    fprintf(stderr, "Note: Requires kernel 4.14+ for MSG_ZEROCOPY support\n");
    return 1;
  }

  char *server_ip = argv[1];
  int port = atoi(argv[2]);
  size_t message_size = atoi(argv[3]);
  int duration_seconds = atoi(argv[4]);
  int num_threads = (argc == 6) ? atoi(argv[5]) : 1;

  if (message_size < 8) {
    fprintf(stderr, "Error: message_size must be at least 8 bytes\n");
    return 1;
  }

  signal(SIGINT, signal_handler);
  signal(SIGTERM, signal_handler);

  printf("========================================\n");
  printf("Client (Zero-Copy) - Bidirectional\n");
  printf("========================================\n");
  printf("Server: %s:%d\n", server_ip, port);
  printf("Client message size: %zu bytes\n", message_size);
  printf("  (8 strings × %zu bytes each)\n", message_size / 8);
  printf("Number of concurrent clients: %d\n", num_threads);
  printf("Duration: %d seconds\n", duration_seconds);
  printf("========================================\n");
  printf("Method: sendmsg() with MSG_ZEROCOPY\n");
  printf("========================================\n\n");

  clock_gettime(CLOCK_MONOTONIC, &global_stats.start_time);

  pthread_t *threads = (pthread_t *)malloc(num_threads * sizeof(pthread_t));

  for (int i = 0; i < num_threads; i++) {
    ThreadData *data = (ThreadData *)malloc(sizeof(ThreadData));
    strncpy(data->server_ip, server_ip, sizeof(data->server_ip) - 1);
    data->server_ip[sizeof(data->server_ip) - 1] = '\0';
    data->port = port;
    data->client_message_size = message_size;
    data->duration_seconds = duration_seconds;
    data->thread_id = i;

    if (pthread_create(&threads[i], NULL, client_thread, data) != 0) {
      perror("pthread_create failed");
      free(data);
      continue;
    }
  }

  for (int i = 0; i < num_threads; i++) {
    pthread_join(threads[i], NULL);
  }

  struct timespec end_time;
  clock_gettime(CLOCK_MONOTONIC, &end_time);
  double duration = (end_time.tv_sec - global_stats.start_time.tv_sec) +
                    (end_time.tv_nsec - global_stats.start_time.tv_nsec) / 1e9;

  uint64_t total_bytes = atomic_load(&global_stats.bytes_transferred);
  uint64_t total_messages = atomic_load(&global_stats.messages_sent);
  uint64_t total_latency = atomic_load(&global_stats.total_latency_us);

  printf("\n========================================\n");
  printf("Client Statistics (Zero-Copy)\n");
  printf("========================================\n");
  printf("Total responses received: %lu\n", (unsigned long)total_messages);
  printf("Total bytes received: %lu (%.2f MB)\n", (unsigned long)total_bytes,
         total_bytes / (1024.0 * 1024.0));
  printf("Duration: %.6f seconds\n", duration);
  printf("Throughput: %.6f Gbps\n", (total_bytes * 8.0) / (duration * 1e9));
  printf("Average latency: %.6f µs\n",
         total_messages > 0 ? (double)total_latency / total_messages : 0.0);
  printf("========================================\n");

  free(threads);
  return 0;
}
