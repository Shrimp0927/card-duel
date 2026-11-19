# Card Game
- The architecture is: server-authoritative client-server architecture.
- Why?
- Consistency of game state is a hard requirement. Security is important, inputs are processed server side. Tradeoffs: latency.
- How to deal with latency?
- Optimistic UI on the client side.
- Use tcp connections
- Why?
- Because the turn based requires reliable delivery of commands that affect game state
