// MT25044 - Part A1: Two-Copy Implementation - Client
// BIDIRECTIONAL REQUEST-RESPONSE ARCHITECTURE
//
// This client implements a chat-like bidirectional communication:
// 1. Client SENDS request message (client's message_size with 8 strings)
// 2. Client RECEIVES server's response message (server's message_size with 8
// strings)
// 3. Uses send() and recv() - two-copy approach (user→kernel→user)
//
// WHY TWO-COPY?
// - send() copies data from user space to kernel space (COPY 1)
// - recv() copies data from kernel space to user space (COPY 2)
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

// Thread data structure - passed to each client thread
typedef struct {
  char server_ip[16];         // Server IP address
  int port;                   // Server port
  size_t client_message_size; // Size of messages CLIENT sends
  int duration_seconds;       // How long to run
  int thread_id;              // Thread identifier
} ThreadData;

// Signal handler for graceful shutdown
void signal_handler(int signum) { running = 0; }

// Client thread function - each thread is an independent client connection
void *client_thread(void *arg) {
  ThreadData *data = (ThreadData *)arg;

  // Create socket for this client thread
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
  // WHY? Client needs to send requests with its own message_size
  Message *client_msg = allocate_message(data->client_message_size);
  if (!client_msg) {
    fprintf(stderr, "[Client %d] Failed to create request message\n",
            data->thread_id);
    close(sock);
    free(data);
    return NULL;
  }

  // Allocate buffer to serialize CLIENT's 8 strings into raw bytes
  // WHY? TCP sends bytes, not pointers. Must send actual string data.
  // SIZE: client_message_size + metadata for 8 length fields
  size_t client_buffer_size = data->client_message_size + 8 * sizeof(size_t);
  char *send_buffer = (char *)malloc(client_buffer_size);
  if (!send_buffer) {
    perror("[Client] Failed to allocate send buffer");
    free_message(client_msg);
    close(sock);
    free(data);
    return NULL;
  }

  // Serialize CLIENT's message once (reuse for all requests)
  size_t serialized_size = serialize_message(client_msg, send_buffer);

  // Allocate buffer to RECEIVE SERVER's response
  // WHY? Need to drain the socket and store server's message
  // SIZE: Large enough to handle any reasonable server message (max 1MB)
  size_t max_server_msg_size = 1024 * 1024; // 1MB max
  char *recv_buffer = (char *)malloc(max_server_msg_size);
  if (!recv_buffer) {
    perror("[Client] Failed to allocate receive buffer");
    free(send_buffer);
    free_message(client_msg);
    close(sock);
    free(data);
    return NULL;
  }

  // Track statistics for this client thread
  uint64_t requests_sent = 0;      // Number of requests sent to server
  uint64_t responses_received = 0; // Number of responses received from server
  uint64_t bytes_sent = 0;         // Total bytes sent to server
  uint64_t bytes_received = 0;     // Total bytes received from server
  uint64_t total_latency_us = 0;   // Total round-trip latency

  struct timespec start, end_time, current;
  clock_gettime(CLOCK_MONOTONIC, &start);
  end_time = start;
  end_time.tv_sec += data->duration_seconds;

  // BIDIRECTIONAL REQUEST-RESPONSE LOOP
  // Pattern: Send client request → Receive server response → Repeat
  while (running) {
    // Check if duration has expired
    clock_gettime(CLOCK_MONOTONIC, &current);
    if (current.tv_sec > end_time.tv_sec ||
        (current.tv_sec == end_time.tv_sec &&
         current.tv_nsec >= end_time.tv_nsec)) {
      break;
    }

    struct timespec req_start, req_end;
    clock_gettime(CLOCK_MONOTONIC, &req_start);

    // STEP 1: SEND client's request message
    // send() performs COPY 1: user space → kernel space (TWO-COPY)
    // Client sends its own message (with 8 strings of client's message_size)
    ssize_t sent = send(sock, send_buffer, serialized_size, 0);

    if (sent < 0) {
      if (errno == EINTR)
        continue; // Interrupted, try again
      perror("[Client] send request failed");
      break;
    }

    if (sent == 0) {
      break; // Connection closed
    }

    // Successfully sent client's request
    bytes_sent += sent;
    requests_sent++;

    // STEP 2: RECEIVE server's response message
    // recv() performs COPY 2: kernel space → user space (TWO-COPY)
    // Server sends its own message (with 8 strings of server's message_size)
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
      break; // Server closed connection
    }

    // Successfully received server's response
    bytes_received += received;
    responses_received++;

    // Calculate round-trip latency
    uint64_t latency = timespec_diff_us(&req_start, &req_end);
    total_latency_us += latency;

    // Show progress every 1 million requests
    if (requests_sent % 1000000 == 0) {
      printf("[Client %d] Sent %lu million requests\n", data->thread_id,
             (unsigned long)(requests_sent / 1000000));
    }
  }

  struct timespec end;
  clock_gettime(CLOCK_MONOTONIC, &end);

  // Update global statistics (thread-safe using atomic operations)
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

  // Print detailed per-client summary
  printf("\n");
  printf(
      "╔════════════════════════════════════════════════════════════════╗\n");
  printf("║ [Client %d] Connection Summary                                 ║\n",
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

  // Cleanup: Free all dynamically allocated memory
  free(recv_buffer);        // Free receive buffer
  free(send_buffer);        // Free send buffer
  free_message(client_msg); // Free client's message and its 8 strings
  close(sock);
  free(data);

  return NULL;
}

int main(int argc, char *argv[]) {
  // Parse command-line arguments
  if (argc < 5 || argc > 6) {
    fprintf(stderr,
            "Usage: %s <server_ip> <port> <message_size> <duration_seconds> "
            "[num_threads]\n",
            argv[0]);
    fprintf(stderr, "\nArguments:\n");
    fprintf(stderr, "  server_ip       - Server IP address\n");
    fprintf(stderr, "  port            - Server port number\n");
    fprintf(stderr,
            "  message_size    - Size of messages CLIENT sends (bytes)\n");
    fprintf(stderr, "  duration        - How long to run (seconds)\n");
    fprintf(stderr,
            "  num_threads     - Number of concurrent clients (default: 1)\n");
    fprintf(stderr, "\nExample: %s 127.0.0.1 9000 1024 10\n", argv[0]);
    fprintf(stderr, "Example: %s 127.0.0.1 9000 512 10 4\n", argv[0]);
    fprintf(stderr, "\nNote: Server can have different message_size!\n");
    return 1;
  }

  char *server_ip = argv[1];
  int port = atoi(argv[2]);
  size_t message_size = atoi(argv[3]);
  int duration_seconds = atoi(argv[4]);
  int num_threads = (argc == 6) ? atoi(argv[5]) : 1;

  // Validate inputs
  if (message_size < 8) {
    fprintf(
        stderr,
        "Error: message_size must be at least 8 bytes (1 byte per string)\n");
    return 1;
  }

  if (num_threads < 1 || num_threads > 1000) {
    fprintf(stderr, "Error: num_threads must be between 1 and 1000\n");
    return 1;
  }

  // Setup signal handler
  signal(SIGINT, signal_handler);
  signal(SIGTERM, signal_handler);

  printf("========================================\n");
  printf("Client (Two-Copy) - Bidirectional\n");
  printf("========================================\n");
  printf("Server: %s:%d\n", server_ip, port);
  printf("Client message size: %zu bytes\n", message_size);
  printf("  (8 strings × %zu bytes each)\n", message_size / 8);
  printf("Number of concurrent clients: %d\n", num_threads);
  printf("Duration: %d seconds\n", duration_seconds);
  printf("========================================\n");
  printf("Pattern:\n");
  printf("  1. Send client request (client's msg_size)\n");
  printf("  2. Receive server response (server's msg_size)\n");
  printf("  3. Repeat\n");
  printf("========================================\n\n");

  clock_gettime(CLOCK_MONOTONIC, &global_stats.start_time);

  pthread_t *threads = (pthread_t *)malloc(num_threads * sizeof(pthread_t));
  if (!threads) {
    perror("Failed to allocate thread array");
    return 1;
  }

  // Create client threads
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

  // Wait for all threads to complete
  for (int i = 0; i < num_threads; i++) {
    pthread_join(threads[i], NULL);
  }

  struct timespec end_time;
  clock_gettime(CLOCK_MONOTONIC, &end_time);
  double duration = (end_time.tv_sec - global_stats.start_time.tv_sec) +
                    (end_time.tv_nsec - global_stats.start_time.tv_nsec) / 1e9;

  // Print final statistics
  uint64_t total_bytes = atomic_load(&global_stats.bytes_transferred);
  uint64_t total_messages = atomic_load(&global_stats.messages_sent);
  uint64_t total_latency = atomic_load(&global_stats.total_latency_us);

  printf("\n========================================\n");
  printf("Client Statistics\n");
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
