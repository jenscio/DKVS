# DKVS – Distributed Key-Value Store

## 1. Progress Summary
- Fully functional local hashtable with chaining.
- Working command-line client with all required operations.
- Local server implemented with fake network.
- Key distribution using SHA-1 ring.
- Support for multiple nodes per server.
- UDP networking layer integrated.
- Quorum logic (`N`, `W`, `R`) implemented.
- Read quorum conflict resolution handled.
- Dump tool for retrieving all values from the ring.
- Multithreaded server with mutex-protected hashtable.
- Proper signal handling with thread masking.

--  
- All provided tests do succeed.
- Personal tests written up to step 4.  
- No personal tests beyond step 5 due to lack of time.

## 2. Specific Remarks
- Step 6 and 7 introduced several technical challenges, including issues with **quorum handling**, **filtering invalid server replies**, and ensuring **consistency under asynchronous communication**.
- We occasionally faced problems with **UDP packet loss** during network operations.
- The integration of the **ring logic with the quorum system** required adapting part of the node lookup to handle overlapping node ranges.
- Debugging across multiple servers and clients was sometimes difficult due to **interleaved outputs** and missing context in error messages.
- **Memory management** became more complex with dynamic buffer allocation for network messages and proper cleanup on failures.
- The **SHA-1 positioning** in the ring sometimes led to unexpected server selection patterns during testing.
- **Message parsing** between get and put requests needed precise handling of null-terminated strings versus raw byte sequences.

## 3. Additional Notes
- No additional remarks.
