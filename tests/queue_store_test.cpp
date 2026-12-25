#include "../src/core/queue_store.hpp"
#include <cassert>
#include <string>
#include <vector>

int main() {
    hub::Queue q;
    assert(q.add({"a","https://example.org/a","a.pkg"}));
    assert(q.progress("a",25,100));
    assert(q.pause("a"));
    assert(q.add({"b","magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567","b.pkg"}));
    assert(q.add({"torrent-a","torrent://0123456789abcdef0123456789abcdef01234567","archive"}));
    assert(q.fail("b"));
    const auto saved = hub::serialize_queue(q);
    hub::Queue restored;
    assert(hub::deserialize_queue(saved,restored));
    assert(restored.items().size()==3);
    assert(hub::is_torrent_job_url(restored.items()[2].url));
    assert(restored.items()[0].received==25 && restored.items()[0].state==hub::State::paused);
    assert(restored.items()[1].state==hub::State::failed);
    const auto before=hub::serialize_queue(restored);

    auto encode_field=[](std::string& out, const std::string& value) {
        out += std::to_string(value.size());
        out.push_back('\n');
        out += value;
    };
    auto make_snapshot=[&](const std::vector<std::vector<std::string>>& records) {
        std::string out="HUBQ1\n"+std::to_string(records.size())+"\n";
        for (const auto& record : records)
            for (const auto& value : record) encode_field(out,value);
        return out;
    };
    const std::vector<std::string> valid_record={
        "id-a","https://example.org/a.pkg","a.pkg","100","25","2"
    };
    auto rejected_without_mutation=[&](const std::string& data) {
        assert(!hub::deserialize_queue(data,restored));
        assert(hub::serialize_queue(restored)==before);
    };

    assert(!hub::deserialize_queue("HUBQ9\n",restored));
    rejected_without_mutation(saved+"garbage");
    rejected_without_mutation("HUBQ1\n10001\n");
    rejected_without_mutation(std::string("HUBQ1") + '\n' + "513" + '\n'); // Reject over-capacity before parsing records.
    auto invalid=valid_record;
    invalid[5]="5"; // Unknown queue state.
    rejected_without_mutation(make_snapshot({invalid}));
    invalid=valid_record;
    invalid[1]="file:///etc/passwd"; // Only HTTP(S) and magnet URLs are accepted.
    rejected_without_mutation(make_snapshot({invalid}));
    invalid=valid_record;
    invalid[3]="10";
    invalid[4]="11"; // Received bytes cannot exceed a known total.
    rejected_without_mutation(make_snapshot({invalid}));
    rejected_without_mutation(make_snapshot({valid_record,valid_record})); // Duplicate ID and filename.
    invalid=valid_record;
    invalid[0]="id-b";
    rejected_without_mutation(make_snapshot({valid_record,invalid})); // Duplicate filename.
    invalid=valid_record;
    invalid[0]="id-c";
    invalid[2]="A.PKG";
    rejected_without_mutation(make_snapshot({valid_record,invalid})); // Case-insensitive filename collision.
    invalid=valid_record;
    invalid[0]=std::string("id") + static_cast<char>(10);
    rejected_without_mutation(make_snapshot({invalid})); // Control byte in ID.
    rejected_without_mutation("HUBQ1\n1\n4\nid"); // Truncated field.

    auto invalid_restore = restored.items();
    invalid_restore.push_back({"", "https://example.org/x", "x.pkg"});
    assert(!restored.restore(invalid_restore));
    assert(hub::serialize_queue(restored)==before);

    hub::Queue empty;
    assert(hub::deserialize_queue(hub::serialize_queue(empty),restored));
    assert(restored.items().empty());
}
