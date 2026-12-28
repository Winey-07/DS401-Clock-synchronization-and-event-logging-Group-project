**Compile Server**
clang server/clock_server.c -o clock_server
**Run Server**
  ./clock_server
**Compile client and christian algorithm**  
clang clients/cristian_client.c synchronization/cristian.c -o cristian_client
**Start the client**
./Christian_client
