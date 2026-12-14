#include <string.h>

#include "systems/outside/icash/icash_lines/tests/icash_lines_doc.h"

enum { DOC_ROOM = ICASH_LINES_BODY_MAX + 4096 };

static unsigned char body[DOC_ROOM];
static uint32_t used;

static const char receipt_extras[] =
    ",'OperationStoreID':1,'OperationNum':17,'OperationDate':'2026-01-09','OperationContragentID':null,"
    "'OperationComment':'','deliveryDatesProvided':false,'OperationCurrencyCode':'EUR',"
    "'OperationPriceWithoutVat':'7.91667','OperationTotalDiscount':'0.00000','OperationCreateDate':'2026-01-09 22:58:40',"
    "'OperationPosCompleteDate':'2026-01-09 23:01:12','OperationExtraParams':'{\\'pt\\':1,\\'tb\\':4}',"
    "'OperationPayments':[{'PaymentID':81,'PaymentSum':'9.50','PaymentPayTypeID':2,'PaymentCardNum':''}],"
    "'OperationPoints':[],'FirstOperationID':5001";

static const char line_extras[] =
    "'OperationSaleItemID':901,'OperationSaleItemHex':'a1b2c3','OperationSaleItemCurrencyCode':'EUR',"
    "'OperationSaleItemDiscount':'0.00000','OperationSaleItemVatPercent':20,'OperationSaleItemPriceRuleID':null,"
    "'SaleItemName':'Product A 0.5 / Продукт А','MeasureUnitName':'pc','MeasureUnitIsInt':1,'SaleItemBarcodes':['0001']";

void doc_begin(void) {
    used = 0;
}

void doc_put(const char *text) {
    for (const char *cursor = text; *cursor != 0 && used < DOC_ROOM; cursor++) {
        body[used] = *cursor == '\'' ? (unsigned char)'"' : (unsigned char)*cursor;
        used++;
    }
}

static void put_member(const char *key, const char *value, bool first) {
    if (value == NULL) return;
    doc_put(first ? "'" : ",'");
    doc_put(key);
    doc_put("':");
    doc_put(value);
}

void doc_put_line(const doc_line *line, bool first) {
    doc_put(first ? "{" : ",{");
    doc_put(line_extras);
    put_member("OperationSaleItemStatus", line->status, false);
    put_member("SaleItemInventoryID", line->inventory, false);
    put_member("OperationSaleItemPMUQuantity", line->quantity, false);
    put_member("OperationSaleItemPrice", line->price, false);
    doc_put("}");
}

void doc_put_lines(const doc_line *line, uint32_t count) {
    doc_put(",'OperationSaleItems':[");
    for (uint32_t index = 0; index < count; index++) doc_put_line(line, index == 0);
    doc_put("]");
}

doc_line doc_plain_line(void) {
    doc_line line = {"'NORMAL'", "'1001'", "'2.00000'", "'4.750000'"};
    return line;
}

doc_receipt doc_plain_receipt(void) {
    doc_receipt receipt = {"5001", "'NORMAL'", "'Sell'", "'2026-01-09 23:01:12'", "2", "'9.50000'", NULL};
    return receipt;
}

void doc_receipt_open(const doc_receipt *receipt) {
    doc_begin();
    doc_put("{'nonce':'1767999672','status':1,'data':{");
    put_member("OperationID", receipt->operation, true);
    if (receipt->operation == NULL) doc_put("'OperationTitle':''");
    put_member("OperationStatus", receipt->status, false);
    put_member("OperationType", receipt->type, false);
    put_member("OperationCompleteDate", receipt->complete, false);
    put_member("OperationCashRegisterID", receipt->cash_register, false);
    put_member("OperationPrice", receipt->price, false);
    doc_put(receipt_extras);
    if (receipt->extra != NULL) doc_put(receipt->extra);
}

void doc_receipt_close(void) {
    doc_put("}}");
}

void doc_whole(const doc_receipt *receipt, const doc_line *lines, uint32_t count) {
    doc_receipt_open(receipt);
    if (lines != NULL) doc_put_lines(lines, count);
    doc_receipt_close();
}

const unsigned char *doc_body(void) {
    return body;
}

uint32_t doc_bytes(void) {
    return used;
}

void doc_pad_to(uint32_t bytes) {
    while (used < bytes && used < DOC_ROOM) {
        body[used] = (unsigned char)' ';
        used++;
    }
}

icash_lines_rc doc_parse(icash_lines_receipt *receipt) {
    memset(receipt, 0x5A, sizeof *receipt);
    return icash_lines_parse(body, used, receipt);
}

bool doc_all_zero(const icash_lines_receipt *receipt) {
    static const icash_lines_receipt zero;
    return memcmp(&zero, receipt, sizeof zero) == 0;
}
