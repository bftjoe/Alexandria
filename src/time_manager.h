#pragma once

struct ThreadData;

void Optimum(int time, int inc);
[[nodiscard]] bool StopEarly();
[[nodiscard]] bool TimeOver(const ThreadData* td);
[[nodiscard]] bool NodesOver(const ThreadData* td);
void ScaleTm(ThreadData* td, const int bestMoveStabilityFactor, const int evalStabilityFactor,
			 const int currentScore, const int prevIdScore, const int prevSearchScore);
