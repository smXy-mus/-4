#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nexus {

// Unified fixed-capacity routing graph for track inserts, buses and FX returns.
// Destination IDs are typed so a Bus 2 can never be confused with Insert 2.
class MixerGraphModel final {
public:
    static constexpr std::size_t kTracks=128;
    static constexpr std::size_t kBuses=32;
    static constexpr std::size_t kFxReturns=16;
    static constexpr std::size_t kNodes=kTracks+kBuses+kFxReturns;
    static constexpr std::size_t kSends=4;

    enum class NodeType : std::uint8_t { track=0, bus=1, fx_return=2, master=3 };
    struct NodeRef {
        NodeType type=NodeType::master;
        std::uint8_t index=0;
        static constexpr NodeRef track(std::uint8_t i) noexcept { return {NodeType::track,i}; }
        static constexpr NodeRef bus(std::uint8_t i) noexcept { return {NodeType::bus,i}; }
        static constexpr NodeRef fx(std::uint8_t i) noexcept { return {NodeType::fx_return,i}; }
        static constexpr NodeRef master() noexcept { return {NodeType::master,0}; }
    };
    struct Send {
        NodeRef destination=NodeRef::master();
        float level=0.0f;
        bool active=false;
    };
    struct Routing {
        NodeRef output=NodeRef::master();
        std::array<Send,kSends> sends{};
    };
    struct ChannelControls {
        float gain=1.0f;
        float pan=0.0f;
        bool muted=false;
        bool solo=false;
    };

    bool set_bus_controls(std::size_t index,ChannelControls value) noexcept {
        if(index>=kBuses||!valid_controls(value))return false;
        buses_[index]=value;return true;
    }
    bool get_bus_controls(std::size_t index,ChannelControls& value) const noexcept {
        if(index>=kBuses)return false;
        value=buses_[index];return true;
    }
    bool set_fx_controls(std::size_t index,ChannelControls value) noexcept {
        if(index>=kFxReturns||!valid_controls(value))return false;
        fx_[index]=value;return true;
    }
    bool get_fx_controls(std::size_t index,ChannelControls& value) const noexcept {
        if(index>=kFxReturns)return false;
        value=fx_[index];return true;
    }

    bool set_output(NodeRef source,NodeRef destination) noexcept {
        std::size_t src=0;
        if(!node_index(source,src)||!valid_destination(destination))return false;
        std::size_t dst=0;
        if(node_index(destination,dst)&&(src==dst||would_create_cycle(src,dst)))return false;
        routing_[src].output=destination;return true;
    }
    bool set_send(NodeRef source,std::size_t slot,NodeRef destination,float level) noexcept {
        std::size_t src=0;
        if(!node_index(source,src)||slot>=kSends||!valid_destination(destination)||
           !finite(level)||level<0.0f||level>1.0f)return false;
        std::size_t dst=0;
        if(node_index(destination,dst)&&(src==dst||would_create_cycle(src,dst)))return false;
        routing_[src].sends[slot]={destination,level,level>0.0f};return true;
    }
    bool clear_send(NodeRef source,std::size_t slot) noexcept {
        std::size_t src=0;
        if(!node_index(source,src)||slot>=kSends)return false;
        routing_[src].sends[slot]={};return true;
    }
    bool get_routing(NodeRef source,Routing& out) const noexcept {
        std::size_t src=0;
        if(!node_index(source,src))return false;
        out=routing_[src];return true;
    }

    void reset() noexcept {
        routing_={};buses_={};fx_={};
    }

private:
    static bool finite(float v) noexcept { return std::isfinite(v); }
    static bool valid_controls(const ChannelControls& c) noexcept {
        return finite(c.gain)&&c.gain>=0.0f&&c.gain<=2.0f&&
               finite(c.pan)&&c.pan>=-1.0f&&c.pan<=1.0f;
    }
    static bool node_index(NodeRef node,std::size_t& out) noexcept {
        switch(node.type){
            case NodeType::track:
                if(node.index>=kTracks)return false;
                out=node.index;return true;
            case NodeType::bus:
                if(node.index>=kBuses)return false;
                out=kTracks+node.index;return true;
            case NodeType::fx_return:
                if(node.index>=kFxReturns)return false;
                out=kTracks+kBuses+node.index;return true;
            case NodeType::master:return false;
            default:return false;
        }
    }
    static bool valid_destination(NodeRef node) noexcept {
        if(node.type==NodeType::master)return node.index==0;
        std::size_t ignored=0;return node_index(node,ignored);
    }
    bool would_create_cycle(std::size_t source,std::size_t destination) const noexcept {
        std::array<std::uint8_t,kNodes> visited{};
        std::array<std::size_t,kNodes> queue{};
        std::size_t head=0,tail=0;
        queue[tail++]=destination;visited[destination]=1;
        while(head<tail){
            const auto node=queue[head++];
            if(node==source)return true;
            const auto enqueue=[&](NodeRef ref) noexcept {
                std::size_t next=0;
                if(node_index(ref,next)&&!visited[next]){
                    visited[next]=1;queue[tail++]=next;
                }
            };
            const auto& route=routing_[node];
            enqueue(route.output);
            for(const auto& send:route.sends)if(send.active)enqueue(send.destination);
        }
        return false;
    }

    std::array<Routing,kNodes> routing_{};
    std::array<ChannelControls,kBuses> buses_{};
    std::array<ChannelControls,kFxReturns> fx_{};
};

} // namespace nexus
