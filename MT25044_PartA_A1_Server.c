// MT25044 - Part A1: Two-Copy Implementation - Server
// BIDIRECTIONAL REQUEST-RESPONSE ARCHITECTURE
//
// This server implements a chat-like bidirectional communication:
// 1. Server RECEIVES client's request message (client's message_size with 8
// strings)
// 2. Server SENDS response message (server's message_size with 8 strings)
// 3. Uses recv() and send() - two-copy approach (user→kernel→user)
//
// WHY TWO-COPY?
// - recv() copies data from kernel space to user space (COPY 1)
// - send() copies data from user space to kernel space (COPY 2)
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

// Thread data structure - passed to each client handler thread
typedef struct {
  int client_socket;          // Socket for this specific client connection
  size_t server_message_size; // Size of messages SERVER sends
  int duration_seconds;       // How long to run
} ThreadData;

// Signal handler for graceful shutdown (Ctrl+C)
void signal_handler(int signum) { running = 0; }

// Client handler thread - one thread per connected client
// This function runs in a separate thread for each client connection
void *handle_client(void *arg) {
  ThreadData *data = (ThreadData *)arg;

  // Create SERVER's response message with 8 dynamically allocated strings
  // WHY? Server needs to send responses with its own message_size
  Message *server_msg = allocate_message(data->server_message_size);
  if (!server_msg) {
    fprintf(stderr, "[Server] Failed to create response message\n");
    close(data->client_socket);
    free(data);
    return NULL;
  }

  // Allocate buffer to serialize SERVER's 8 strings into raw bytes
  // WHY? TCP sends bytes, not pointers. Must send actual string data.
  // SIZE: server_message_size + metadata for 8 length fields
  size_t server_buffer_size = data->server_message_size + 8 * sizeof(size_t);
  char *send_buffer = (char *)malloc(server_buffer_size);
  if (!send_buffer) {
    perror("[Server] Failed to allocate send buffer");
    free_message(server_msg);
    close(data->client_socket);
    free(data);
    return NULL;
  }

  // Serialize SERVER's message once (reuse for all responses)
  size_t serialized_size = serialize_message(server_msg, send_buffer);

  // Allocate buffer to RECEIVE CLIENT's request
  // WHY? Need to drain the socket and store client's message
  // SIZE: Large enough to handle any reasonable client message (max 1MB)
  size_t max_client_msg_size = 1024 * 1024; // 1MB max
  char *recv_buffer = (char *)malloc(max_client_msg_size);
  if (!recv_buffer) {
    perror("[Server] Failed to allocate receive buffer");
    free(send_buffer);
    free_message(server_msg);
    close(data->client_socket);
    free(data);
    return NULL;
  }

  // Track statistics for this client connection
  uint64_t requests_received = 0; // Number of client requests received
  uint64_t responses_sent = 0;    // Number of server responses sent
  uint64_t bytes_received = 0;    // Total bytes received from client
  uint64_t bytes_sent = 0;        // Total bytes sent to client

  struct timespec start, end_time, current;
  clock_gettime(CLOCK_MONOTONIC, &start);
  end_time = start;
  end_time.tv_sec += data->duration_seconds;

  printf("[Server] Client handler started\n");

  // BIDIRECTIONAL REQUEST-RESPONSE LOOP
  // Pattern: Receive client request → Send server response → Repeat
  while (running) {
    // Check if duration has expired
    clock_gettime(CLOCK_MONOTONIC, &current);
    if (current.tv_sec > end_time.tv_sec ||
        (current.tv_sec == end_time.tv_sec &&
         current.tv_nsec >= end_time.tv_nsec)) {
      break;
    }

    // STEP 1: RECEIVE client's request message
    // recv() performs COPY 1: kernel space → user space (TWO-COPY)
    // Client sends its own message (with 8 strings of client's message_size)
    ssize_t received =
        recv(data->client_socket, recv_buffer, max_client_msg_size, 0);

    if (received < 0) {
      if (errno == EINTR)
        continue; // Interrupted, try again
      perror("[Server] recv request failed");
      break;
    }

    if (received == 0) {
      printf("[Server] Client disconnected\n");
      break; // Client closed connection
    }

    // Successfully received client's request
    bytes_received += received;
    requests_received++;

    // Show progress every 1 million requests
    if (requests_received % 1000000 == 0) {
      printf("[Server] Processed %lu million requests\n",
             (unsigned long)(requests_received / 1000000));
    }

    // STEP 2: SEND server's response message
    // send() performs COPY 2: user space → kernel space (TWO-COPY)
    // Server sends its own message (with 8 strings of server's message_size)
    ssize_t sent = send(data->client_socket, send_buffer, serialized_size, 0);

    if (sent < 0) {
      if (errno == EINTR)
        continue;
      perror("[Server] send response failed");
      break;
    }

    if (sent == 0) {
      break; // Connection closed
    }

    // Successfully sent server's response
    bytes_sent += sent;
    responses_sent++;
  }

  struct timespec end;
  clock_gettime(CLOCK_MONOTONIC, &end);

  // Update global statistics (thread-safe using atomic operations)
  atomic_fetch_add(&global_stats.bytes_transferred, bytes_sent);
  atomic_fetch_add(&global_stats.messages_sent, responses_sent);

  // Calculate averages
  double avg_request_size =
      requests_received > 0 ? (double)bytes_received / requests_received : 0.0;
  double avg_response_size =
      responses_sent > 0 ? (double)bytes_sent / responses_sent : 0.0;

  // Print detailed per-client handler summary
  printf("\n");
  printf(
      "╔════════════════════════════════════════════════════════════════╗\n");
  printf(
      "║ [Server] Client Handler Summary                                ║\n");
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

  // Cleanup: Free all dynamically allocated memory
  free(recv_buffer);        // Free receive buffer
  free(send_buffer);        // Free send buffer
  free_message(server_msg); // Free server's message and its 8 strings
  close(data->client_socket);
  free(data);

  return NULL;
}

int main(int argc, char *argv[]) {
  // Parse command-line arguments
  if (argc < 4 || argc > 5) {
    fprintf(
        stderr,
        "Usage: %s <port> <message_size> <duration_seconds> [max_clients]\n",
        argv[0]);
    fprintf(stderr, "\nArguments:\n");
    fprintf(stderr, "  port            - Port number to listen on\n");
    fprintf(stderr,
            "  message_size    - Size of messages SERVER sends (bytes)\n");
    fprintf(stderr, "  duration        - How long to run (seconds)\n");
    fprintf(stderr,
            "  max_clients     - Max concurrent clients (default: 100)\n");
    fprintf(stderr, "\nExample: %s 9000 1024 10\n", argv[0]);
    fprintf(stderr, "Example: %s 9000 4096 10 50\n", argv[0]);
    fprintf(stderr, "\nNote: Client can have different message_size!\n");
    return 1;
  }

  int port = atoi(argv[1]);
  size_t message_size = atoi(argv[2]);
  int duration_seconds = atoi(argv[3]);
  int max_clients = (argc == 5) ? atoi(argv[4]) : 100;

  // Validate inputs
  if (message_size < 8) {
    fprintf(
        stderr,
        "Error: message_size must be at least 8 bytes (1 byte per string)\n");
    return 1;
  }

  if (max_clients < 1 || max_clients > 1000) {
    fprintf(stderr, "Error: max_clients must be between 1 and 1000\n");
    return 1;
  }

  // Setup signal handler for graceful shutdown
  signal(SIGINT, signal_handler);
  signal(SIGTERM, signal_handler);

  printf("========================================\n");
  printf("Server (Two-Copy) - Bidirectional\n");
  printf("========================================\n");
  printf("Port: %d\n", port);
  printf("Server message size: %zu bytes\n", message_size);
  printf("  (8 strings × %zu bytes each)\n", message_size / 8);
  printf("Duration: %d seconds\n", duration_seconds);
  printf("Max concurrent clients: %d\n", max_clients);
  printf("========================================\n");
  printf("Pattern:\n");
  printf("  1. Receive client request (client's msg_size)\n");
  printf("  2. Send server response (server's msg_size)\n");
  printf("  3. Repeat\n");
  printf("========================================\n\n");

  // Create server socket
  int server_socket = socket(AF_INET, SOCK_STREAM, 0);
  if (server_socket < 0) {
    perror("socket failed");
    return 1;
  }

  // Allow port reuse (useful for quick restarts)
  int opt = 1;
  if (setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) <
      0) {
    perror("setsockopt failed");
    close(server_socket);
    return 1;
  }

  // Bind to port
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

  // Listen for connections
  if (listen(server_socket, max_clients) < 0) {
    perror("listen failed");
    close(server_socket);
    return 1;
  }

  printf("[Server] Listening on port %d...\n\n", port);

  clock_gettime(CLOCK_MONOTONIC, &global_stats.start_time);

  // Dynamically allocate thread array based on max_clients
  pthread_t *threads = (pthread_t *)malloc(max_clients * sizeof(pthread_t));
  if (!threads) {
    perror("Failed to allocate thread array");
    close(server_socket);
    return 1;
  }
  int thread_count = 0;

  // Accept client connections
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

    // Create thread data for this client
    ThreadData *data = (ThreadData *)malloc(sizeof(ThreadData));
    data->client_socket = client_socket;
    data->server_message_size = message_size;
    data->duration_seconds = duration_seconds;

    // Create handler thread for this client
    if (pthread_create(&threads[thread_count], NULL, handle_client, data) !=
        0) {
      perror("pthread_create failed");
      close(client_socket);
      free(data);
      continue;
    }

    // Detach thread so it cleans up automatically when done
    pthread_detach(threads[thread_count]);
    thread_count++;
  }

  if (thread_count >= max_clients) {
    printf("\n[Server] Max clients (%d) reached.\n", max_clients);
  }

  printf("\n[Server] Press Ctrl+C to stop...\n");

  // Wait for signal
  while (running) {
    sleep(1);
  }

  printf("\n[Server] Shutting down...\n");

  // Cleanup
  free(threads);
  close(server_socket);

  // Print final statistics
  struct timespec end_time;
  clock_gettime(CLOCK_MONOTONIC, &end_time);
  double duration = (end_time.tv_sec - global_stats.start_time.tv_sec) +
                    (end_time.tv_nsec - global_stats.start_time.tv_nsec) / 1e9;

  printf("\n========================================\n");
  printf("Server Statistics\n");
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
