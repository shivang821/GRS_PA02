// MT25044 - Part A3: Zero-Copy Implementation - Server
// BIDIRECTIONAL REQUEST-RESPONSE ARCHITECTURE
//
// This server implements a chat-like bidirectional communication:
// 1. Server RECEIVES client's request message (client's message_size with 8
// strings)
// 2. Server SENDS response message (server's message_size with 8 strings)
// 3. Uses recvmsg() and sendmsg() with MSG_ZEROCOPY - zero-copy approach
//
// WHY ZERO-COPY?
// - sendmsg() with MSG_ZEROCOPY flag uses true zero-copy
// - Kernel DMA directly from user-space buffers to NIC
// - No CPU copy at all (requires kernel 4.14+)
//
// MESSAGE STRUCTURE:
// - Both client and server create messages with exactly 8 string fields
// - Each string is dynamically allocated using malloc()
// - Total size of all 8 strings = message_size (divided equally)
// - Message sizes can be different for client and server

#include "MT25044_PartA_Common.h"

// Global statistics and running flag
Stats global_stats = {0};
volatile sig_atomic_t running = 1;

// Thread data structure
typedef struct {
  int client_socket;
  size_t server_message_size;
  int duration_seconds;
} ThreadData;

// Signal handler
void signal_handler(int signum) { running = 0; }

// Client handler thread
void *handle_client(void *arg) {
  ThreadData *data = (ThreadData *)arg;

  // Create SERVER's response message with 8 dynamically allocated strings
  Message *server_msg = allocate_message(data->server_message_size);
  if (!server_msg) {
    fprintf(stderr, "[Server] Failed to create response message\n");
    close(data->client_socket);
    free(data);
    return NULL;
  }

  // Prepare iovec for SERVER's response (scatter-gather I/O)
  struct iovec send_iov[16]; // 8 for lengths + 8 for data

  // Set up iovec for field lengths
  send_iov[0].iov_base = &server_msg->field1_len;
  send_iov[0].iov_len = sizeof(size_t);
  send_iov[1].iov_base = &server_msg->field2_len;
  send_iov[1].iov_len = sizeof(size_t);
  send_iov[2].iov_base = &server_msg->field3_len;
  send_iov[2].iov_len = sizeof(size_t);
  send_iov[3].iov_base = &server_msg->field4_len;
  send_iov[3].iov_len = sizeof(size_t);
  send_iov[4].iov_base = &server_msg->field5_len;
  send_iov[4].iov_len = sizeof(size_t);
  send_iov[5].iov_base = &server_msg->field6_len;
  send_iov[5].iov_len = sizeof(size_t);
  send_iov[6].iov_base = &server_msg->field7_len;
  send_iov[6].iov_len = sizeof(size_t);
  send_iov[7].iov_base = &server_msg->field8_len;
  send_iov[7].iov_len = sizeof(size_t);

  // Set up iovec for field data
  send_iov[8].iov_base = server_msg->field1;
  send_iov[8].iov_len = server_msg->field1_len;
  send_iov[9].iov_base = server_msg->field2;
  send_iov[9].iov_len = server_msg->field2_len;
  send_iov[10].iov_base = server_msg->field3;
  send_iov[10].iov_len = server_msg->field3_len;
  send_iov[11].iov_base = server_msg->field4;
  send_iov[11].iov_len = server_msg->field4_len;
  send_iov[12].iov_base = server_msg->field5;
  send_iov[12].iov_len = server_msg->field5_len;
  send_iov[13].iov_base = server_msg->field6;
  send_iov[13].iov_len = server_msg->field6_len;
  send_iov[14].iov_base = server_msg->field7;
  send_iov[14].iov_len = server_msg->field7_len;
  send_iov[15].iov_base = server_msg->field8;
  send_iov[15].iov_len = server_msg->field8_len;

  // Allocate buffer to RECEIVE CLIENT's request
  size_t max_client_msg_size = 1024 * 1024; // 1MB max
  char *recv_buffer = (char *)malloc(max_client_msg_size);
  if (!recv_buffer) {
    perror("[Server] Failed to allocate receive buffer");
    free_message(server_msg);
    close(data->client_socket);
    free(data);
    return NULL;
  }

  // Track statistics
  uint64_t requests_received = 0;
  uint64_t responses_sent = 0;
  uint64_t bytes_received = 0;
  uint64_t bytes_sent = 0;

  struct timespec start, end_time, current;
  clock_gettime(CLOCK_MONOTONIC, &start);
  end_time = start;
  end_time.tv_sec += data->duration_seconds;

  printf("[Server] Client handler started (Zero-Copy)\n");

  // BIDIRECTIONAL REQUEST-RESPONSE LOOP
  while (running) {
    clock_gettime(CLOCK_MONOTONIC, &current);
    if (current.tv_sec > end_time.tv_sec ||
        (current.tv_sec == end_time.tv_sec &&
         current.tv_nsec >= end_time.tv_nsec)) {
      break;
    }

    // STEP 1: RECEIVE client's request
    ssize_t received =
        recv(data->client_socket, recv_buffer, max_client_msg_size, 0);

    if (received < 0) {
      if (errno == EINTR)
        continue;
      perror("[Server] recv request failed");
      break;
    }

    if (received == 0) {
      printf("[Server] Client disconnected\n");
      break;
    }

    bytes_received += received;
    requests_received++;

    if (requests_received % 1000000 == 0) {
      printf("[Server] Processed %lu million requests\n",
             (unsigned long)(requests_received / 1000000));
    }

    // STEP 2: SEND server's response using sendmsg with MSG_ZEROCOPY
    struct msghdr msg_hdr = {0};
    msg_hdr.msg_iov = send_iov;
    msg_hdr.msg_iovlen = 16;

    // MSG_ZEROCOPY: Kernel uses DMA directly from user buffers
    ssize_t sent = sendmsg(data->client_socket, &msg_hdr, MSG_ZEROCOPY);

    if (sent < 0) {
      if (errno == EINTR)
        continue;
      // MSG_ZEROCOPY might not be supported on all systems
      if (errno == ENOTSUP || errno == EOPNOTSUPP) {
        // Fallback to regular sendmsg
        sent = sendmsg(data->client_socket, &msg_hdr, 0);
        if (sent < 0) {
          if (errno == EINTR)
            continue;
          perror("[Server] sendmsg response failed");
          break;
        }
      } else {
        perror("[Server] sendmsg response failed");
        break;
      }
    }

    if (sent == 0) {
      break;
    }

    bytes_sent += sent;
    responses_sent++;
  }

  struct timespec end;
  clock_gettime(CLOCK_MONOTONIC, &end);

  // Update global statistics
  atomic_fetch_add(&global_stats.bytes_transferred, bytes_sent);
  atomic_fetch_add(&global_stats.messages_sent, responses_sent);

  // Calculate averages
  double avg_request_size =
      requests_received > 0 ? (double)bytes_received / requests_received : 0.0;
  double avg_response_size =
      responses_sent > 0 ? (double)bytes_sent / responses_sent : 0.0;

  // Print detailed summary
  printf("\n");
  printf(
      "╔════════════════════════════════════════════════════════════════╗\n");
  printf("║ [Server] Client Handler Summary (Zero-Copy)                   ║\n");
  printf(
      "╠════════════════════════════════════════════════════════════════╣\n");
  printf("║ Request-Response Pairs: %-38lu ║\n",
         (unsigned long)requests_received);
  printf(
      "╠════════════════════════════════════════════════════════════════╣\n");
  printf(
      "║ INCOMING (Client → Server):                                    ║\n");
  printf("║   Messages received:    %-38lu ║\n",
         (unsigned long)requests_received);
  printf("║   Total bytes received: %-20lu (%-11.2f MB) ║\n",
         (unsigned long)bytes_received, bytes_received / (1024.0 * 1024.0));
  printf("║   Avg bytes/message:    %-38.2f ║\n", avg_request_size);
  printf(
      "╠════════════════════════════════════════════════════════════════╣\n");
  printf(
      "║ OUTGOING (Server → Client):                                    ║\n");
  printf("║   Messages sent:        %-38lu ║\n", (unsigned long)responses_sent);
  printf("║   Total bytes sent:     %-20lu (%-11.2f MB) ║\n",
         (unsigned long)bytes_sent, bytes_sent / (1024.0 * 1024.0));
  printf("║   Avg bytes/message:    %-38.2f ║\n", avg_response_size);
  printf(
      "╠════════════════════════════════════════════════════════════════╣\n");
  printf("║ Size ratio (out/in):    %-33.2fx ║\n",
         avg_request_size > 0 ? avg_response_size / avg_request_size : 0.0);
  printf(
      "╚════════════════════════════════════════════════════════════════╝\n");
  printf("\n");

  // Cleanup
  free(recv_buffer);
  free_message(server_msg);
  close(data->client_socket);
  free(data);

  return NULL;
}

int main(int argc, char *argv[]) {
  if (argc < 4 || argc > 5) {
    fprintf(
        stderr,
        "Usage: %s <port> <message_size> <duration_seconds> [max_clients]\n",
        argv[0]);
    fprintf(stderr, "\nNote: Client can have different message_size!\n");
    fprintf(stderr, "Note: Requires kernel 4.14+ for MSG_ZEROCOPY support\n");
    return 1;
  }

  int port = atoi(argv[1]);
  size_t message_size = atoi(argv[2]);
  int duration_seconds = atoi(argv[3]);
  int max_clients = (argc == 5) ? atoi(argv[4]) : 100;

  if (message_size < 8) {
    fprintf(stderr, "Error: message_size must be at least 8 bytes\n");
    return 1;
  }

  signal(SIGINT, signal_handler);
  signal(SIGTERM, signal_handler);

  printf("========================================\n");
  printf("Server (Zero-Copy) - Bidirectional\n");
  printf("========================================\n");
  printf("Port: %d\n", port);
  printf("Server message size: %zu bytes\n", message_size);
  printf("  (8 strings × %zu bytes each)\n", message_size / 8);
  printf("Duration: %d seconds\n", duration_seconds);
  printf("Max concurrent clients: %d\n", max_clients);
  printf("========================================\n");
  printf("Method: sendmsg() with MSG_ZEROCOPY\n");
  printf("========================================\n\n");

  int server_socket = socket(AF_INET, SOCK_STREAM, 0);
  if (server_socket < 0) {
    perror("socket failed");
    return 1;
  }

  int opt = 1;
  setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  struct sockaddr_in server_addr = {0};
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = INADDR_ANY;
  server_addr.sin_port = htons(port);

  if (bind(server_socket, (struct sockaddr *)&server_addr,
           sizeof(server_addr)) < 0) {
    perror("bind failed");
    close(server_socket);
    return 1;
  }

  if (listen(server_socket, max_clients) < 0) {
    perror("listen failed");
    close(server_socket);
    return 1;
  }

  printf("[Server] Listening on port %d...\n\n", port);

  clock_gettime(CLOCK_MONOTONIC, &global_stats.start_time);

  pthread_t *threads = (pthread_t *)malloc(max_clients * sizeof(pthread_t));
  int thread_count = 0;

  while (running && thread_count < max_clients) {
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);

    int client_socket =
        accept(server_socket, (struct sockaddr *)&client_addr, &client_len);

    if (client_socket < 0) {
      if (errno == EINTR)
        continue;
      perror("accept failed");
      break;
    }

    printf("[Server] Client connected from %s\n",
           inet_ntoa(client_addr.sin_addr));

    ThreadData *data = (ThreadData *)malloc(sizeof(ThreadData));
    data->client_socket = client_socket;
    data->server_message_size = message_size;
    data->duration_seconds = duration_seconds;

    if (pthread_create(&threads[thread_count], NULL, handle_client, data) !=
        0) {
      perror("pthread_create failed");
      close(client_socket);
      free(data);
      continue;
    }

    pthread_detach(threads[thread_count]);
    thread_count++;
  }

  printf("\n[Server] Press Ctrl+C to stop...\n");

  while (running) {
    sleep(1);
  }

  printf("\n[Server] Shutting down...\n");

  free(threads);
  close(server_socket);

  struct timespec end_time;
  clock_gettime(CLOCK_MONOTONIC, &end_time);
  double duration = (end_time.tv_sec - global_stats.start_time.tv_sec) +
                    (end_time.tv_nsec - global_stats.start_time.tv_nsec) / 1e9;

  printf("\n========================================\n");
  printf("Server Statistics (Zero-Copy)\n");
  printf("========================================\n");
  printf("Total responses sent: %lu\n",
         (unsigned long)atomic_load(&global_stats.messages_sent));
  printf("Total bytes sent: %lu (%.2f MB)\n",
         (unsigned long)atomic_load(&global_stats.bytes_transferred),
         atomic_load(&global_stats.bytes_transferred) / (1024.0 * 1024.0));
  printf("Duration: %.6f seconds\n", duration);
  printf("Throughput: %.6f Gbps\n",
         (atomic_load(&global_stats.bytes_transferred) * 8.0) /
             (duration * 1e9));
  printf("========================================\n");

  return 0;
}
