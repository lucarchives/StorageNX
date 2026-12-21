// Mises à jour et DLC installés : lecture et suppression par les services de la console.
#include "uninstall.hpp"
#include "lang.hpp"
#include <algorithm>
#include <cstring>
#include <switch.h>

namespace {
struct Record { NcmContentMetaKey key; u8 storage; u8 pad[7]; }; // un contenu dans la fiche d'un jeu
static_assert(sizeof(Record) == 24);
const size_t RECORDS_MAX = 4096;

struct Ns {
    Service s{};
    bool ok = false, own = false;
    Ns() {
        if (R_FAILED(nsInitialize())) return;
        own = hosversionAtLeast(3, 0, 0);
        if (own) ok = R_SUCCEEDED(nsGetApplicationManagerInterface(&s));
        else s = *nsGetServiceSession_ApplicationManagerInterface(), ok = true;
        if (!ok) nsExit();
    }
    ~Ns() { if (ok) { if (own) serviceClose(&s); nsExit(); } }
    bool records(u64 app, std::vector<Record>& v) {
        const struct { u64 offset, app; } in = {0, app};
        s32 n = 0;
        v.assign(RECORDS_MAX, {});
        Result rc = serviceDispatchInOut(&s, 17, in, n, .buffer_attrs = {SfBufferAttr_HipcMapAlias | SfBufferAttr_Out},
            .buffers = {{v.data(), v.size() * sizeof(Record)}});
        if (R_FAILED(rc) || n < 0 || n >= (s32)RECORDS_MAX) return false; // liste peut-être coupée : ne rien risquer
        v.resize(n);
        return true;
    }
    bool drop(u64 app) { return R_SUCCEEDED(serviceDispatchIn(&s, 27, app)); }
    bool push(u64 app, const std::vector<Record>& v) {
        if (v.empty()) return true; // il ne reste rien d'installé : pas de fiche
        const struct { u8 event; u8 pad[7]; u64 app; } in = {3, {}, app}; // 3 : installé
        for (int i = 0; i < 5; i++) {
            if (R_SUCCEEDED(serviceDispatchIn(&s, 16, in, .buffer_attrs = {SfBufferAttr_HipcMapAlias | SfBufferAttr_In},
                .buffers = {{v.data(), v.size() * sizeof(Record)}}))) return true;
            svcSleepThread(200'000'000);
        }
        return false;
    }
    void forgetControl(u64 app) { serviceDispatchIn(&s, 404, app); }
};

struct Ncm {
    NcmContentMetaDatabase db{};
    NcmContentStorage cs{};
    bool service = false, hasDb = false, hasCs = false;
    explicit Ncm(NcmStorageId id) {
        service = R_SUCCEEDED(ncmInitialize());
        hasDb = service && R_SUCCEEDED(ncmOpenContentMetaDatabase(&db, id));
        hasCs = service && R_SUCCEEDED(ncmOpenContentStorage(&cs, id));
    }
    ~Ncm() {
        if (hasCs) ncmContentStorageClose(&cs);
        if (hasDb) ncmContentMetaDatabaseClose(&db);
        if (service) ncmExit();
    }
    bool ok() const { return hasDb && hasCs; }
    bool infos(const NcmContentMetaKey& k, std::vector<NcmContentInfo>& out) {
        out.clear();
        for (;;) {
            NcmContentInfo part[32];
            s32 n = 0;
            if (R_FAILED(ncmContentMetaDatabaseListContentInfo(&db, &n, part, 32, &k, out.size()))) return false;
            out.insert(out.end(), part, part + n);
            if (n < 32) return true;
        }
    }
};

bool wanted(const Record& r) {
    return (r.key.type == NcmContentMetaType_Patch || r.key.type == NcmContentMetaType_AddOnContent || r.key.type == NcmContentMetaType_DataPatch)
        && (r.storage == NcmStorageId_SdCard || r.storage == NcmStorageId_BuiltInUser);
}
Installed::Type typeOf(u8 t) {
    return t == NcmContentMetaType_Patch ? Installed::UPDATE : t == NcmContentMetaType_AddOnContent ? Installed::DLC : Installed::DLC_UPDATE;
}

// Jeu ouvert, en pause, ou qui sert à lancer les homebrews.
bool inUse(u64 app, bool& used) {
    if (R_FAILED(pmdmntInitialize())) return false;
    u64 pid = 0, program = 0;
    bool ok = true;
    used = false;
    Result rc = pmdmntGetApplicationProcessId(&pid);
    if (R_FAILED(rc)) ok = rc == MAKERESULT(15, 1); // aucun jeu ne tourne ; toute autre erreur : dans le doute, refuser
    else {
        ok = R_SUCCEEDED(pminfoInitialize());
        if (ok) {
            ok = R_SUCCEEDED(pminfoGetProgramId(&program, pid));
            used = ok && (program & ~0xFFFull) == (app & ~0xFFFull);
            pminfoExit();
        }
    }
    pmdmntExit();
    return ok;
}

struct Console : Registry {
    Ns& ns; Ncm& ncm;
    u64 app;
    Record item;
    std::vector<Record> before, after;
    std::vector<u8> meta; // copie de l'entrée, pour la remettre
    std::vector<NcmContentInfo> files;
    Console(Ns& n, Ncm& c, u64 a) : ns(n), ncm(c), app(a) {}

    bool prepare() {
        u64 size = 0, got = 0;
        if (!ncm.infos(item.key, files) || files.empty()) return false;
        if (R_FAILED(ncmContentMetaDatabaseGetSize(&ncm.db, &size, &item.key)) || !size || size > (4 << 20)) return false;
        meta.resize(size);
        return R_SUCCEEDED(ncmContentMetaDatabaseGet(&ncm.db, &item.key, &got, meta.data(), size)) && got == size;
    }
    bool removeEntry() override {
        return R_SUCCEEDED(ncmContentMetaDatabaseRemove(&ncm.db, &item.key)) && R_SUCCEEDED(ncmContentMetaDatabaseCommit(&ncm.db));
    }
    bool restoreEntry() override {
        return R_SUCCEEDED(ncmContentMetaDatabaseSet(&ncm.db, &item.key, meta.data(), meta.size())) && R_SUCCEEDED(ncmContentMetaDatabaseCommit(&ncm.db));
    }
    bool dropRecord() override { return ns.drop(app); }
    bool pushRecord(bool with) override { return ns.push(app, with ? before : after); }
    bool deleteFiles() override {
        std::vector<NcmContentId> ids;
        for (auto& f : files) ids.push_back(f.content_id);
        // Un fichier encore utilisé par un autre contenu reste en place.
        std::vector<u8> orphan(ids.size());
        static_assert(sizeof(bool) == 1);
        if (R_FAILED(ncmContentMetaDatabaseLookupOrphanContent(&ncm.db, (bool*)orphan.data(), ids.data(), ids.size()))) return false;
        bool ok = true;
        for (size_t i = 0; i < ids.size(); i++) {
            bool has = false;
            if (!orphan[i]) continue;
            if (R_FAILED(ncmContentStorageHas(&ncm.cs, &has, &ids[i]))) ok = false;
            else if (has && R_FAILED(ncmContentStorageDelete(&ncm.cs, &ids[i]))) ok = false;
        }
        return ok;
    }
    void refresh() override {
        // Sans cela, la console peut continuer à exiger la mise à jour supprimée.
        if (item.key.type == NcmContentMetaType_Patch && hosversionAtLeast(6, 0, 0) && R_SUCCEEDED(avmInitialize())) {
            u32 v = 0;
            for (auto& r : after) if (r.key.type == NcmContentMetaType_Application || r.key.type == NcmContentMetaType_Patch) v = std::max(v, r.key.version);
            avmPushLaunchVersion(app, v);
            avmExit();
        }
        ns.forgetControl(app);
    }
};
}

std::string loadContents(uint64_t app, std::vector<Installed>& out) {
    out.clear();
    Ns ns;
    std::vector<Record> records;
    if (!ns.ok || !ns.records(app, records)) return tr("Le contenu de ce jeu n'a pas pu être lu.");
    for (auto id : {NcmStorageId_SdCard, NcmStorageId_BuiltInUser}) {
        if (std::none_of(records.begin(), records.end(), [&](auto& r) { return r.storage == id && wanted(r); })) continue;
        Ncm ncm(id);
        if (!ncm.ok()) return tr("Le contenu de ce jeu n'a pas pu être lu.");
        for (auto& r : records) {
            if (r.storage != id || !wanted(r)) continue;
            bool has = false;
            std::vector<NcmContentInfo> files;
            if (R_FAILED(ncmContentMetaDatabaseHas(&ncm.db, &has, &r.key)) || !has || !ncm.infos(r.key, files)) continue; // connu mais pas installé
            Installed i{typeOf(r.key.type), r.key.id, r.key.version, id == NcmStorageId_SdCard, 0};
            for (auto& f : files) { u64 s = 0; ncmContentInfoSizeToU64(&f, &s); i.size += s; }
            out.push_back(i);
        }
    }
    return "";
}

std::string uninstall(uint64_t app, const Installed& item) {
    const char* nothing = tr("Suppression impossible. Rien n'a été modifié.");
    bool used = false;
    if (!inUse(app, used)) return nothing;
    if (used) return tr("Fermez d'abord ce jeu. S'il sert à lancer StorageNX, passez par un autre jeu.");
    Ns ns;
    Ncm ncm(item.sd ? NcmStorageId_SdCard : NcmStorageId_BuiltInUser);
    if (!ns.ok || !ncm.ok()) return nothing;
    Console c(ns, ncm, app);
    if (!ns.records(app, c.before)) return nothing;
    int found = 0;
    for (auto& r : c.before) {
        bool same = wanted(r) && typeOf(r.key.type) == item.type && r.key.id == item.id && r.key.version == item.version && (r.storage == NcmStorageId_SdCard) == item.sd;
        if (same) c.item = r, found++; else c.after.push_back(r);
    }
    if (found != 1 || !c.prepare()) return nothing;
    switch (removeInstalled(c)) {
        case Removal::DONE: return "";
        case Removal::FILES_LEFT: return tr("Supprimé du jeu, mais une partie de la place n'a pas été libérée.");
        case Removal::UNCHANGED: return nothing;
        default: return tr("Suppression interrompue. Redémarrez la console : ce jeu sera peut-être à réinstaller.");
    }
}

std::string uninstallGame(uint64_t app) {
    const char* failed = tr("La console a refusé de supprimer ce jeu.");
    bool used = false, left = true;
    if (!inUse(app, used)) return failed;
    if (used) return tr("Fermez d'abord ce jeu. S'il sert à lancer StorageNX, passez par un autre jeu.");
    Ns ns;
    if (!ns.ok) return failed;
    Result rc = nsDeleteApplicationCompletely(app); // la même demande que le menu HOME
    if (R_SUCCEEDED(rc)) ns.forgetControl(app);
    // Ce qui compte est ce qui reste, pas seulement la réponse.
    if (R_SUCCEEDED(nsIsAnyApplicationEntityInstalled(app, &left))) return left ? failed : "";
    return R_SUCCEEDED(rc) ? "" : failed;
}
