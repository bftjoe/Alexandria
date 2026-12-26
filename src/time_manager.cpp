#include "time_manager.h"
#include "position.h"
#include "search.h"
#include <algorithm>
#include "misc.h"

// Calculate how much time to spend on searching a move
void Optimum(int time, int inc) {
    // If ccrl sent us a negative time just assume we have a workable amount of time to search for a move
    if (time < 0) time = 1000;
    // Reserve some time overhead to avoid timing out in the engine-gui communication process
    const int safety_overhead = std::min(25, time / 2);
    // if we received a movetime command we need to spend exactly that amount of time on the move, so we don't scale
    if (searchInfo.movetimeset) {
        searchInfo.stoptimeMax = searchInfo.starttime + time - safety_overhead;
        searchInfo.stoptimeOpt = searchInfo.starttime + time - safety_overhead;
        return;
    }
    const bool cyclicTC = searchInfo.movestogo != 0;
    const int movesToGo  = cyclicTC ? std::min(searchInfo.movestogo, 50) : 50;
    const auto timeLeft = std::max(1, time + inc * (movesToGo - 1) - safety_overhead * (2 + movesToGo));
    double optScale = 0;
    if(cyclicTC){
        optScale = std::min(0.90 / movesToGo, 0.88 * time / double(timeLeft));
    }
    else{
        optScale = std::min(optScaleFixed() / 1000.0, optScaleTimeLeft() / 1000.0 * time / double(timeLeft));
    }
    // optime is the time we use to stop if we just cleared a depth
    const auto optime =  optScale * timeLeft;
    searchInfo.stoptimeBaseOpt = optime;
    searchInfo.stoptimeOpt = searchInfo.starttime + searchInfo.stoptimeBaseOpt;
    // Never use more than 76% of the total time left for a single move
    const auto maxtime = 0.76 * time - safety_overhead;
    searchInfo.stoptimeMax = searchInfo.starttime + maxtime;
}

bool StopEarly() {
    // check if we used all the nodes/movetime we had or if we used more than our lowerbound of time
    return (searchInfo.timeset || searchInfo.movetimeset) && GetTimeMs() > searchInfo.stoptimeOpt;
}

void ScaleTm(ThreadData* td, const int bestMoveStabilityFactor, const int evalStabilityFactor,
             const int currentScore, const int prevIdScore, const int prevSearchScore) {
    const double bestmoveScale[5] = {bmScale1() / 100.0, bmScale2() / 100.0, bmScale3() / 100.0, bmScale4() / 100.0, bmScale5() / 100.0};
    const double evalScale[5] = {evalScale1() / 100.0, evalScale2() / 100.0, evalScale3() / 100.0, evalScale4() / 100.0, evalScale5() / 100.0};
    const int bestmove = GetBestMove();
    // Calculate how many nodes were spent on checking the best move
    const double bestMoveNodesFraction = static_cast<double>(nodeSpentTable[FromTo(bestmove)]) / static_cast<double>(td->nodes);
    const double nodeScalingFactor = (nodeTmBase() / 100.0 - bestMoveNodesFraction) * (nodeTmMultiplier() / 100.0);
    const double bestMoveScalingFactor = bestmoveScale[bestMoveStabilityFactor];
    const double evalScalingFactor = evalScale[evalStabilityFactor];
    const int idScoreDrop = prevIdScore == SCORE_NONE ? 0 : (prevIdScore - currentScore);
    const int searchScoreDrop = prevSearchScore == SCORE_NONE ? 0 : (prevSearchScore - currentScore);
    const double scoreLoss = scoreTmBase() / 100.0
        + scoreTmIDPrev() / 1000.0 * idScoreDrop
        + scoreTmPrevSearch() / 1000.0 * searchScoreDrop;
    const double scoreScalingFactor = std::clamp(scoreLoss, scoreTmClampMin() / 100.0, scoreTmClampMax() / 100.0);
    // Scale the search time based on how many nodes we spent and how the best move changed
    searchInfo.stoptimeOpt = std::min<uint64_t>(searchInfo.starttime + searchInfo.stoptimeBaseOpt * nodeScalingFactor
        * bestMoveScalingFactor * evalScalingFactor * scoreScalingFactor, searchInfo.stoptimeMax);

}

bool NodesOver(const ThreadData* td) {
    // check if we used all the nodes/movetime we had or if we used more than our lowerbound of time
    return searchInfo.nodeset && td->nodes >= searchInfo.nodeslimit;
}

bool TimeOver(const ThreadData* td) {
    // check if more than Maxtime passed and we have to stop
    return NodesOver(td) || ((searchInfo.timeset || searchInfo.movetimeset)
                             && ((td->nodes & 1023) == 1023)
                             && GetTimeMs() > searchInfo.stoptimeMax);
}
