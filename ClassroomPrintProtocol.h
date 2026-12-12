/*
 * ClassroomPrintProtocol.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Wire protocol of Classroom Print (Veyon feature messages). The numbers are part of the
 * protocol: new commands are only ever appended, so plugins of different versions on teacher
 * and student computers still understand each other (an unknown command is ignored).
 *
 *   Master -> Server : ListJobs, GetChunk, ReleaseJob, ForceDefaultPrinter, ReleaseDefaultPrinter
 *   Server -> Master : JobList, Chunk   (replies, carry the feature UID of the request)
 *   Server -> Worker : Notice*, ApplyDefaultPrinter   (hidden feature, student's session)
 */

#pragma once

namespace PrintProtocol
{

enum Commands
{
	ListJobsCommand = 0,
	JobListCommand = 1,
	GetChunkCommand = 2,
	ChunkCommand = 3,
	ReleaseJobCommand = 4,
	ForceDefaultPrinterCommand = 5,
	ReleaseDefaultPrinterCommand = 6,
	NoticeJobReceivedCommand = 7,
	NoticeJobPrintedCommand = 8,
	NoticeJobDiscardedCommand = 9,
	ApplyDefaultPrinterCommand = 10
};

enum class Argument
{
	Jobs = 1,           // QVariantList of QVariantMap (id, user, document, pages, bytes, received)
	JobId = 2,          // QString
	Offset = 3,         // qlonglong
	Total = 4,          // qlonglong: size of the whole PDF
	Data = 5,           // QByteArray
	Outcome = 6,        // int: Printed / Discarded
	Document = 7,       // QString: name of the document (for notices)
	NoticeSeconds = 8,  // int
	Enable = 9,         // bool
	Error = 10,         // QString
	ShowNotice = 11,    // bool: the Master asks the Server to show the student a notice
	ForceActive = 12    // bool (in JobList): the virtual printer is forced as default on this computer
};

enum Outcome
{
	OutcomePrinted = 1,
	OutcomeDiscarded = 2
};

// Size of one piece of a PDF in a Chunk reply.
constexpr int ChunkBytes = 128 * 1024;

} // namespace PrintProtocol
