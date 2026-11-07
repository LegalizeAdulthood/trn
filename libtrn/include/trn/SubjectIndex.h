/* trn/SubjectIndex.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SUBJECT_INDEX_H
#define TRN_SUBJECT_INDEX_H

#include <string>
#include <string_view>
#include <vector>

struct Subject;
struct HashTable;

struct SubjectIndex
{
    void     clear();
    void     clear_short_hash();
    void     check_for_near_subj(Subject *current_subj);
    void     rekey(Subject *subj, std::string &new_subj);
    Subject *find_or_create(std::string new_subj, std::string_view new_key);
    void     remove_empty(const Subject *subj);
    void     splice_after(Subject *after, Subject *range_first, Subject *range_last);
    void     set_order(const std::vector<Subject *> &order);

    HashTable *hash{};
    HashTable *short_hash{};
    Subject   *first{};
    Subject   *last{};
    int        count{};
};

#endif
