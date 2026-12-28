#include "nexus/mixer_graph.hpp"
#include <cassert>
#include <cmath>
#include <limits>

int main(){
    using Graph=nexus::MixerGraphModel;
    Graph graph;
    Graph::Routing route{};
    assert(graph.get_routing(Graph::NodeRef::track(0),route));
    assert(route.output.type==Graph::NodeType::master);

    // A normal track -> bus -> FX return -> master signal path.
    assert(graph.set_output(Graph::NodeRef::track(0),Graph::NodeRef::bus(1)));
    assert(graph.set_output(Graph::NodeRef::bus(1),Graph::NodeRef::fx(2)));
    assert(graph.set_output(Graph::NodeRef::fx(2),Graph::NodeRef::master()));
    assert(graph.set_output(Graph::NodeRef::track(3),Graph::NodeRef::bus(1)));
    assert(graph.set_send(Graph::NodeRef::track(3),0,Graph::NodeRef::fx(2),0.4f));
    assert(graph.get_routing(Graph::NodeRef::track(3),route));
    assert(route.sends[0].active&&route.sends[0].destination.type==Graph::NodeType::fx_return);
    assert(std::fabs(route.sends[0].level-0.4f)<0.0001f);

    // All four send slots are independently addressable and levels can be edited.
    for(std::size_t slot=0;slot<Graph::kSends;++slot){
        const float level=0.15f+static_cast<float>(slot)*0.1f;
        assert(graph.set_send(Graph::NodeRef::track(7),slot,Graph::NodeRef::bus(4),level));
    }
    assert(graph.get_routing(Graph::NodeRef::track(7),route));
    for(std::size_t slot=0;slot<Graph::kSends;++slot){
        assert(route.sends[slot].active);
        assert(route.sends[slot].destination.type==Graph::NodeType::bus);
        assert(route.sends[slot].destination.index==4);
    }
    assert(graph.set_send(Graph::NodeRef::track(7),2,Graph::NodeRef::fx(5),0.72f));
    assert(graph.get_routing(Graph::NodeRef::track(7),route));
    assert(route.sends[2].destination.type==Graph::NodeType::fx_return);
    assert(std::fabs(route.sends[2].level-0.72f)<0.0001f);
    assert(graph.clear_send(Graph::NodeRef::track(7),1));
    assert(graph.get_routing(Graph::NodeRef::track(7),route)&&!route.sends[1].active);
    assert(!graph.set_send(Graph::NodeRef::track(7),Graph::kSends,Graph::NodeRef::master(),0.2f));

    // Cycles are checked across mixed node types and both output/send edges.
    assert(!graph.set_output(Graph::NodeRef::fx(2),Graph::NodeRef::track(0)));
    assert(!graph.set_send(Graph::NodeRef::bus(1),1,Graph::NodeRef::track(3),0.5f));
    assert(!graph.set_output(Graph::NodeRef::bus(1),Graph::NodeRef::bus(1)));
    assert(!graph.set_send(Graph::NodeRef::track(0),0,Graph::NodeRef::track(0),0.2f));

    // Typed boundaries prevent invalid track/bus/return indices.
    assert(!graph.set_output(Graph::NodeRef::track(128),Graph::NodeRef::master()));
    assert(!graph.set_output(Graph::NodeRef::bus(32),Graph::NodeRef::master()));
    assert(!graph.set_output(Graph::NodeRef::fx(16),Graph::NodeRef::master()));
    assert(!graph.set_output(Graph::NodeRef::master(),Graph::NodeRef::track(0)));
    assert(!graph.set_output(Graph::NodeRef::master(),Graph::NodeRef::master()));
    assert(!graph.set_send(Graph::NodeRef::track(0),4,Graph::NodeRef::master(),0.5f));
    assert(!graph.set_send(Graph::NodeRef::track(0),0,Graph::NodeRef::master(),1.1f));
    assert(!graph.set_send(Graph::NodeRef::track(0),0,Graph::NodeRef::master(),std::numeric_limits<float>::quiet_NaN()));

    Graph::ChannelControls controls{};
    controls.gain=1.5f;controls.pan=-0.25f;controls.muted=true;
    assert(graph.set_bus_controls(1,controls));
    Graph::ChannelControls read{};
    assert(graph.get_bus_controls(1,read));
    assert(read.gain==1.5f&&read.pan==-0.25f&&read.muted);
    assert(!graph.set_bus_controls(32,controls));
    controls.gain=2.1f;
    assert(!graph.set_fx_controls(0,controls));
    controls={};controls.solo=true;
    assert(graph.set_fx_controls(15,controls));
    assert(graph.get_fx_controls(15,read)&&read.solo);
    assert(!graph.get_fx_controls(16,read));

    assert(graph.clear_send(Graph::NodeRef::track(3),0));
    assert(graph.get_routing(Graph::NodeRef::track(3),route));
    assert(!route.sends[0].active);
    graph.reset();
    assert(graph.get_routing(Graph::NodeRef::track(0),route));
    assert(route.output.type==Graph::NodeType::master);
    return 0;
}
