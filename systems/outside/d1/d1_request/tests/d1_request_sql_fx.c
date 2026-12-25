#include <string.h>

#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

const char fx_sql_resv_changed[] =
    "SELECT * FROM (SELECT strftime('%Y-%m-%dT%H:%M:%f', updated_at) AS k, substr(id, 1, 40) AS id, subst"
    "r(event_id, 1, 40) AS event, CASE WHEN table_id LIKE 'none:%' THEN 'none' ELSE substr(table_id, 1, 2"
    "0) END AS tbl, party_size AS party, substr(arrival_time, 1, 8) AS arrival, substr(status, 1, 16) AS "
    "status, substr(cancelled_at, 1, 40) AS cancelled, substr(created_at, 1, 40) AS created, substr(updat"
    "ed_at, 1, 40) AS updated, substr(language, 1, 8) AS lang, substr(name, 1, 128) AS name, substr(phone"
    ", 1, 32) AS phone, substr(email, 1, 128) AS email, substr(notes, 1, 1024) AS notes, substr(cancellat"
    "ion_reason, 1, 128) AS reason FROM reservations) WHERE k > ? OR (k = ? AND id > ?) ORDER BY k, id LI"
    "MIT 25";

const char fx_sql_resv_all[] =
    "SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(event_id, 1, 40) AS event, CASE WHEN table_id "
    "LIKE 'none:%' THEN 'none' ELSE substr(table_id, 1, 20) END AS tbl, party_size AS party, substr(arriv"
    "al_time, 1, 8) AS arrival, substr(status, 1, 16) AS status, substr(cancelled_at, 1, 40) AS cancelled"
    ", substr(created_at, 1, 40) AS created, substr(updated_at, 1, 40) AS updated, substr(language, 1, 8)"
    " AS lang, substr(name, 1, 128) AS name, substr(phone, 1, 32) AS phone, substr(email, 1, 128) AS emai"
    "l, substr(notes, 1, 1024) AS notes, substr(cancellation_reason, 1, 128) AS reason FROM reservations)"
    " WHERE id > ? ORDER BY id LIMIT 25";

const char fx_sql_missing[] =
    "SELECT substr(value, 1, 40) AS id FROM json_each(?) WHERE value NOT IN (SELECT id FROM reservations)";

const char fx_sql_check[] =
    "SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(event_id, 1, 40) AS event, CASE WHEN table_id "
    "LIKE 'none:%' THEN 'none' ELSE substr(table_id, 1, 20) END AS tbl, party_size AS party, substr(arriv"
    "al_time, 1, 8) AS arrival, substr(status, 1, 16) AS status, substr(cancelled_at, 1, 40) AS cancelled"
    ", substr(created_at, 1, 40) AS created, substr(updated_at, 1, 40) AS updated, substr(language, 1, 8)"
    " AS lang, substr(name, 1, 128) AS name, substr(phone, 1, 32) AS phone, substr(email, 1, 128) AS emai"
    "l, substr(notes, 1, 1024) AS notes, substr(cancellation_reason, 1, 128) AS reason FROM reservations)"
    " WHERE id = ?";

const char fx_sql_series[] =
    "SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(name, 1, 120) AS name FROM event_series) WHERE"
    " id > ? ORDER BY id LIMIT 200";

const char fx_sql_update[] =
    "UPDATE reservations SET table_id = CASE WHEN ? THEN ? ELSE table_id END, party_size = CASE WHEN ? TH"
    "EN ? ELSE party_size END, arrival_time = CASE WHEN ? THEN ? ELSE arrival_time END, notes = CASE WHEN"
    " ? THEN ? ELSE notes END, updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status"
    " = 'active'";

const char fx_sql_cancel[] =
    "UPDATE reservations SET status = 'cancelled', cancelled_at = ?, cancellation_reason = ?, updated_at "
    "= strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'active'";

const char fx_sql_reinstate[] =
    "UPDATE reservations SET status = 'active', cancelled_at = NULL, cancellation_reason = NULL, updated_"
    "at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'cancelled'";

const char fx_sql_book[] =
    "INSERT INTO reservations (id, event_id, table_id, party_size, arrival_time, name, phone, email, norm"
    "alized_email, opt_in, manage_token, status, language, notes, published_to_telegram, published_at, co"
    "nfirmation_email_sent) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 'active', ?, ?, 1, strftime('%Y-%m-%"
    "dT%H:%M:%SZ', 'now'), 1)";

const char fx_sql_events[] =
    "WITH p AS (SELECT substr(id, 1, 40) AS id, start_datetime, end_datetime, brand_id, status, name, CAS"
    "E WHEN json_valid(data) THEN data END AS d FROM event) SELECT p.id AS id, substr(p.start_datetime, 1"
    ", 40) AS starts, substr(p.end_datetime, 1, 40) AS ends, substr(p.brand_id, 1, 40) AS brand, substr(p"
    ".status, 1, 16) AS status, substr(p.name, 1, 120) AS name, substr(json_extract(p.d, '$.series_id'), "
    "1, 40) AS series, (SELECT group_concat(substr(x.value, 1, 40), ',') FROM (SELECT value FROM json_eac"
    "h(p.d, '$.extra_brand_ids') LIMIT 9) AS x) AS extra, json_extract(p.d, '$.sold_out') AS sold_out, su"
    "bstr(json_extract(CASE WHEN json_valid(s.data) THEN s.data END, '$.event_type[0]'), 1, 16) AS kind F"
    "ROM p LEFT JOIN event_series AS s ON s.id = json_extract(p.d, '$.series_id') WHERE p.id > ? ORDER BY"
    " p.id LIMIT 50";

const char fx_sql_event_content_head[] =
    "WITH p AS(SELECT substr(id,1,40)id,start_datetime,end_datetime,"
    "CASE WHEN json_valid(data)THEN data END d FROM event),"
    "s AS(SELECT id,CASE WHEN json_valid(data)THEN data END d FROM event_series),"
    "r AS(SELECT p.id,"
    "NULLIF(CASE COALESCE(json_type(p.d,'$.djs'),'null')WHEN'text'"
    "THEN substr(json_extract(p.d,'$.djs'),1,1025)WHEN'null'THEN NULL ELSE 0 END,'')e0,"
    "NULLIF(CASE COALESCE(json_type(s.d,'$.default_djs'),'null')WHEN'text'"
    "THEN substr(json_extract(s.d,'$.default_djs'),1,1025)WHEN'null'THEN NULL ELSE 0 END,'')f0,"
    "NULLIF(CASE COALESCE(json_type(p.d,'$.description_en'),'null')WHEN'text'"
    "THEN substr(json_extract(p.d,'$.description_en'),1,4097)WHEN'null'THEN NULL ELSE 0 END,'')e1,"
    "NULLIF(CASE COALESCE(json_type(s.d,'$.default_description_en'),'null')WHEN'text'"
    "THEN substr(json_extract(s.d,'$.default_description_en'),1,4097)WHEN'null'THEN NULL ELSE 0 END,'')f1,"
    "NULLIF(CASE COALESCE(json_type(p.d,'$.description_bg'),'null')WHEN'text'"
    "THEN substr(json_extract(p.d,'$.description_bg'),1,8193)WHEN'null'THEN NULL ELSE 0 END,'')e2,"
    "NULLIF(CASE COALESCE(json_type(s.d,'$.default_description_bg'),'null')WHEN'text'"
    "THEN substr(json_extract(s.d,'$.default_description_bg'),1,8193)WHEN'null'THEN NULL ELSE 0 END,'')f2,"
    "NULLIF(CASE COALESCE(json_type(p.d,'$.short_description_en'),'null')WHEN'text'"
    "THEN substr(json_extract(p.d,'$.short_description_en'),1,513)WHEN'null'THEN NULL ELSE 0 END,'')e3,"
    "NULLIF(CASE COALESCE(json_type(s.d,'$.default_short_description_en'),'null')WHEN'text'"
    "THEN substr(json_extract(s.d,'$.default_short_description_en'),1,513)WHEN'null'THEN NULL ELSE 0 END,'')f3,"
    "NULLIF(CASE COALESCE(json_type(p.d,'$.short_description_bg'),'null')WHEN'text'"
    "THEN substr(json_extract(p.d,'$.short_description_bg'),1,1025)WHEN'null'THEN NULL ELSE 0 END,'')e4,"
    "NULLIF(CASE COALESCE(json_type(s.d,'$.default_short_description_bg'),'null')WHEN'text'"
    "THEN substr(json_extract(s.d,'$.default_short_description_bg'),1,1025)WHEN'null'THEN NULL ELSE 0 END,'')f4,"
    "NULLIF(CASE COALESCE(json_type(p.d,'$.dress_code'),'null')WHEN'text'"
    "THEN substr(json_extract(p.d,'$.dress_code'),1,257)WHEN'null'THEN NULL ELSE 0 END,'')e5,"
    "NULLIF(CASE COALESCE(json_type(s.d,'$.default_dress_code'),'null')WHEN'text'"
    "THEN substr(json_extract(s.d,'$.default_dress_code'),1,257)WHEN'null'THEN NULL ELSE 0 END,'')f5,"
    "NULLIF(CASE COALESCE(json_type(p.d,'$.dress_code_bg'),'null')WHEN'text'"
    "THEN substr(json_extract(p.d,'$.dress_code_bg'),1,513)WHEN'null'THEN NULL ELSE 0 END,'')e6,"
    "NULLIF(CASE COALESCE(json_type(s.d,'$.default_dress_code_bg'),'null')WHEN'text'"
    "THEN substr(json_extract(s.d,'$.default_dress_code_bg'),1,513)WHEN'null'THEN NULL ELSE 0 END,'')f6,";

const char fx_sql_event_content_tail[] =
    "CASE COALESCE(json_type(p.d,'$.ticket_type'),'null')WHEN'array'"
    "THEN CASE WHEN json_array_length(p.d,'$.ticket_type')>0 THEN json_extract(p.d,'$.ticket_type')END"
    " WHEN'null'THEN NULL ELSE 0 END ta,"
    "CASE COALESCE(json_type(s.d,'$.series_ticket_type'),'null')WHEN'array'"
    "THEN CASE WHEN json_array_length(s.d,'$.series_ticket_type')>0 THEN json_extract(s.d,'$.series_ticket_type')END"
    " WHEN'null'THEN NULL ELSE 0 END tb,"
    "CASE COALESCE(json_type(p.d,'$.event_image'),'null')WHEN'array'"
    "THEN CASE WHEN json_array_length(p.d,'$.event_image')>0 THEN json_extract(p.d,'$.event_image')END"
    " WHEN'null'THEN NULL ELSE 0 END ia,"
    "CASE COALESCE(json_type(s.d,'$.event_series_image'),'null')WHEN'array'"
    "THEN CASE WHEN json_array_length(s.d,'$.event_series_image')>0 THEN json_extract(s.d,'$.event_series_image')END"
    " WHEN'null'THEN NULL ELSE 0 END ib "
    "FROM p LEFT JOIN s ON s.id=json_extract(p.d,'$.series_id') "
    "WHERE p.id>? AND datetime(COALESCE(NULLIF(p.end_datetime,''),p.start_datetime))>=datetime('now')"
    " ORDER BY p.id LIMIT 5),"
    "q AS(SELECT id,COALESCE(e0,f0)djs,COALESCE(e1,f1)description_en,COALESCE(e2,f2)description_bg,"
    "COALESCE(e3,f3)short_description_en,COALESCE(e4,f4)short_description_bg,"
    "COALESCE(e5,f5)dress_code,COALESCE(e6,f6)dress_code_bg,COALESCE(ta,tb)tx,COALESCE(ia,ib)ix FROM r)"
    "SELECT id,djs,description_en,description_bg,short_description_en,short_description_bg,dress_code,dress_code_bg,"
    "CASE WHEN tx=0 THEN 0 WHEN tx IS NOT NULL THEN(SELECT json_group_array(CASE WHEN json_type(v.value)='object'"
    "THEN json_object('name',substr(json_extract(v.value,'$.name'),1,129),"
    "'name_en',substr(json_extract(v.value,'$.name_en'),1,65),"
    "'name_bg',substr(json_extract(v.value,'$.name_bg'),1,129),'price',json_extract(v.value,'$.price'),"
    "'sort_order',json_extract(v.value,'$.sort_order'),'per_person',json_extract(v.value,'$.per_person'))"
    "ELSE json_object('bad',1)END)FROM(SELECT value FROM json_each(tx)LIMIT 17)v)END tickets,"
    "CASE WHEN ix=0 THEN 0 WHEN ix IS NOT NULL THEN(SELECT json_group_array(CASE WHEN json_type(v.value)='object'"
    "THEN json_object('storage_path',substr(json_extract(v.value,'$.storage_path'),1,257),"
    "'variant',substr(json_extract(v.value,'$.variant'),1,33),'sort_order',json_extract(v.value,'$.sort_order'))"
    "ELSE json_object('bad',1)END)FROM(SELECT value FROM json_each(ix)LIMIT 17)v)END images FROM q";

core_str_t fx_sql_event_content_join(char room[5008]) {
    size_t head_len = strlen(fx_sql_event_content_head);
    size_t tail_len = strlen(fx_sql_event_content_tail);
    if (head_len + tail_len + 1u > 5008u) return (core_str_t){NULL, 0};
    memcpy(room, fx_sql_event_content_head, head_len);
    memcpy(room + head_len, fx_sql_event_content_tail, tail_len + 1u);
    return (core_str_t){room, head_len + tail_len};
}
