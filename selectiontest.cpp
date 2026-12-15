#include "selection.hpp"
#include <cassert>
#include <iostream>
struct Card {bool picked=false,removed=false;};
int main(){
    Gesture drag;
    drag.start(2,68,64);drag.track(72,59,-1);assert(!drag.moving&&drag.target==-2);
    drag.track(73,58,3);assert(drag.moving&&drag.target==3);
    drag.track(69,64,-2);assert(drag.moving&&drag.target==-2);
    drag.cancel();assert(drag.index==-1&&!drag.moving);
    std::vector<Card> frames(5);
    frames[0].picked=frames[3].picked=true;
    std::vector<int> ids(5,-1);
    moveFrames(frames,ids,payload(frames,2),1);
    assert(ids[2]==1&&ids[0]==-1&&frames[0].picked&&frames[3].picked);
    moveFrames(frames,ids,payload(frames,3),0);
    assert(ids[0]==0&&ids[3]==0&&payload(frames).empty());
    Removals bin;
    frames[3].picked=frames[2].picked=true;
    assert(bin.remove(frames)==2);
    assert(!included(frames[3],false)&&!included(frames[2],true)&&payload(frames).empty());
    frames[0].picked=true;
    assert(bin.remove(frames)==1&&bin.remove(frames)==0);
    assert(bin.undo(frames)==1&&included(frames[0],false)&&!included(frames[2],false));
    assert(bin.undo(frames)==2&&ids[2]==1&&included(frames[2],false)&&!included(frames[2],true));
    assert(bin.undo(frames)==0);
    std::cout<<"Selection, drag threshold, group move, cancel, removal, undo: PASS\n";
}

