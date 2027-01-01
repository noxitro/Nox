// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

using System.Text;

namespace MakeAllIncludeHeader;

	public class CodeWriter : IDisposable
	{
		public enum ScopeType
		{
			/// <summary>
			/// 宣言 {};
			/// </summary>
			Decl,

			/// <summary>
			/// 定義 {}
			/// </summary>
			Define,

			/// <summary>
			/// 宣言(丸括弧) ();
			/// </summary>
			Decl_Paren
		}

		#region 非公開フィールド
		private StreamWriter _stream;

		private Stack<ScopeType> _scopeStack = new Stack<ScopeType>();
		private Stack<string> _nestList = new Stack<string>();

		/// <summary>
		/// 書き出し先のパス。閉じるまではメモリ (_stream の下の MemoryStream) に溜める
		/// </summary>
		private readonly string _filePath;

		private bool _isClosed = false;
		#endregion

		/// <summary>
		/// 閉じたときに path へ書き出します。中身が既存のファイルと同じなら書き込みません
		/// </summary>
		/// <param name="path"></param>
		public CodeWriter(string path)
		{
			//	BOM なしの UTF-8 で書く (Encoding.UTF8 は BOM を付ける)。AGENTS.md の「ファイル形式」
			_stream = new StreamWriter(new MemoryStream(), new UTF8Encoding(false));
			_filePath = path;
		}


		public void Dispose()
		{
			//  ネストのエラーチェック
			if (_nestList.Count > 0 || _scopeStack.Count > 0)
			{
#if DEBUG
				Console.WriteLine("ネストが正しく記述されていません thisName: ", _filePath);
#endif
			}

			Close();
		}

		/// <summary>
		/// 溜めた中身をファイルへ書き出します。
		/// 既存のファイルと中身が同じなら書き込まず、更新日時を変えない。all_include.h は app.h から
		/// 読まれるので、更新日時が毎回新しくなると、中身が同じでも app と runtime が再コンパイルされる
		/// </summary>
		public void Close()
		{
			if (_isClosed)
			{
				return;
			}
			_isClosed = true;

			_stream.Flush();
			MemoryStream memoryStream = (MemoryStream)_stream.BaseStream;
			ReadOnlySpan<byte> content = memoryStream.GetBuffer().AsSpan(0, (int)memoryStream.Length);
			if (IsSameContent(_filePath, content) == false)
			{
				using FileStream fileStream = new(_filePath, FileMode.Create, FileAccess.Write);
				fileStream.Write(content);
			}
			_stream.Close();
		}

		private static bool IsSameContent(string path, ReadOnlySpan<byte> content)
		{
			FileInfo fileInfo = new(path);
			if (fileInfo.Exists == false || fileInfo.Length != content.Length)
			{
				return false;
			}
			return File.ReadAllBytes(path).AsSpan().SequenceEqual(content);
		}



		public void Push()
		{
			_nestList.Push("\t");
		}

		public void PushScope(ScopeType scopeType)
		{
			_scopeStack.Push(scopeType);

			switch (scopeType)
			{
				case ScopeType.Define:
				case ScopeType.Decl:
					WriteLine("{");
					break;

				case ScopeType.Decl_Paren:
					WriteLine("(");
					break;

				default:
					System.Diagnostics.Debug.Assert(false, $"未実装の項目:{scopeType.ToString()}");
					break;
			}

			Push();
		}

		public void Pop()
		{
			_nestList.Pop();
		}

		public void PopScope()
		{
			Pop();  //  先にネストを抜けてから

			ScopeType scopeType = _scopeStack.Pop();

			switch (scopeType)
			{
				case ScopeType.Decl:
					WriteLine("};");
					break;

				case ScopeType.Define:
					WriteLine("}");
					break;

				case ScopeType.Decl_Paren:
					WriteLine(");");
					break;

				default:
					System.Diagnostics.Debug.Assert(false, $"未実装の項目:{scopeType.ToString()}");
					break;
			}

		}

		/// <summary>
		/// スコープ無しの書き込み
		/// </summary>
		/// <param name="str"></param>
		public void WriteLineNoneScope(string str)
		{
			_stream.WriteLine(str);
		}

		public void WriteLineNoneScope(string str, params object[] args) => WriteLineNoneScope(string.Format(str, args));

		public void Write(string str)
		{

			_stream.Write(str);
		}

		public void WriteNoneScope(string str)
		{
			_stream.WriteLine(str);
		}

		public void WriteNest()
		{
			string str = string.Empty;
			foreach (var nest in _nestList)
			{
				str = nest + str;
			}
			_stream.Write(str);
		}

		/// <summary>
		/// スコープありの書き込み
		/// </summary>
		/// <param name="str"></param>
		public void WriteLine(string str)
		{
			foreach (var nest in _nestList)
			{
				str = nest + str;
			}
			_stream.WriteLine(str);
		}

		public void WriteLine(string str, params object[] args)
		{
			WriteLine(string.Format(str, args));
		}

		public void WriteNewLine(int line = 1)
		{
			for (int i = 0; i < line; i++)
			{
				_stream.WriteLine(string.Empty);
			}
		}


	}
