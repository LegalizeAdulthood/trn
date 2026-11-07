/* trn/ngdata.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_NGDATA_H
#define TRN_NGDATA_H

#include <config/typedef.h>
#include <trn/enum-flags.h>
#include <trn/NewsgroupData.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

struct NewsgroupOrder
{
    NewsgroupData *first();
    NewsgroupData *last();
    void           clear();
    void           sync_links();
    void           append(NewsgroupData *np);
    void           pop();
    bool           move(NewsgroupData *np, NewsgroupNum newnum);
    void           sort();

    // TODO: private
    void renumber();

    std::vector<NewsgroupData *> order; // current newsgroup order
    NewsgroupData               *first_newsgroup{};
    NewsgroupData               *last_newsgroup{};
};

extern NewsgroupOrder g_ng_order;

extern std::vector<NewsgroupData>   g_newsgroup_data;        // all newsgroup data
extern NewsgroupNum                 g_newsgroup_count;       // all newsgroups in our current newsrc(s)
extern NewsgroupNum                 g_newsgroup_to_read;     //
extern ArticleUnread                g_newsgroup_min_to_read; // == TR_ONE or TR_NONE
extern NewsgroupData *g_newsgroup_ptr;         // current newsgroup data ptr
extern NewsgroupData *g_current_newsgroup;     // stable current newsgroup so we can ditz with g_ngptr
extern NewsgroupData *g_recent_newsgroup;      // the prior newsgroup we visited
extern NewsgroupData *g_start_here;            // set to the first newsgroup with unread news on startup
extern ArticleNum     g_abs_first;             // 1st real article in current newsgroup
extern ArticleNum     g_first_art;             // minimum unread article number in newsgroup
extern ArticleNum     g_last_art;              // maximum article number in newsgroup
extern ArticleUnread  g_missing_count;         // for reports on missing articles
extern std::string    g_moderated;             //
extern bool           g_redirected;            //
extern std::string    g_redirected_to;         //
extern bool           g_threaded_group;        //
extern NewsgroupData *g_ng_go_newsgroup_ptr;   //
extern ArticleNum     g_ng_go_art_num;         //
extern bool           g_novice_delays;         // +f
extern bool           g_in_ng;                 // true if in a newsgroup

void newsgroup_data_init();
void set_newsgroup(NewsgroupData *np);
NewsgroupData *newsgroup_next(NewsgroupData *np);
NewsgroupData *newsgroup_prev(NewsgroupData *np);
int            access_newsgroup();
void           chdir_news_dir();
void grow_newsgroup(ArticleNum new_last);
void newsgroup_skip();

#endif
